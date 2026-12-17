#pragma once
#include "Coordinates.h"
#include "Protocol.h"
#include <z64.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <unordered_map>
#include <vector>
namespace sohcraft {
inline bool NativeBodyActor(const Actor* actor) {
    return actor && actor->update && (actor->category==ACTORCAT_NPC || actor->category==ACTORCAT_ENEMY || actor->category==ACTORCAT_BOSS);
}
// Rocks, boulders, pots, bushes, signs, gossip stones and similar props stop Link
// through OoT's OC push, not through scene collision. Only resting ones count:
// a carried prop has a parent, and a thrown one is still moving.
inline bool NativeSolidProp(const Actor* actor) {
    return actor && actor->update && actor->category==ACTORCAT_PROP && actor->colChkInfo.mass==MASS_IMMOVABLE
        && !actor->parent && std::abs(actor->speedXZ)<1.0f && std::abs(actor->velocity.y)<1.0f;
}
inline bool NativeSolidActor(const Actor* actor) {
    return NativeBodyActor(actor) || NativeSolidProp(actor);
}
// Gold Skulltulas intentionally remain NPCs in Zelda's actor scheduling.
// Their native hostile flag and active damage colliders still make them enemies.
inline bool NativeCombatActor(const Actor* actor) {
    return actor && actor->update && (actor->category==ACTORCAT_ENEMY || actor->category==ACTORCAT_BOSS
        || (actor->category==ACTORCAT_NPC && actor->id==ACTOR_EN_SW && (actor->params&0xE000)
            && (actor->flags&ACTOR_FLAG_HOSTILE)));
}
inline bool NativeWeaponTarget(const Actor* actor) {
    return actor && actor->update && (NativeCombatActor(actor) || (actor->category!=ACTORCAT_NPC && actor->category!=ACTORCAT_PLAYER));
}
template<class F> void BodyElements(Collider* c,F fn) {
    switch(c->shape) {
        case COLSHAPE_CYLINDER: {
            auto* s=reinterpret_cast<ColliderCylinder*>(c);
            fn(s->info,Point{double(s->dim.pos.x),double(s->dim.pos.y+s->dim.yShift),double(s->dim.pos.z)},float(s->dim.radius),float(s->dim.height));break;
        }
        case COLSHAPE_JNTSPH: {
            auto* s=reinterpret_cast<ColliderJntSph*>(c);if(s->count<0 || s->count>128) break;
            for(int i=0;i<s->count;++i) {auto& e=s->elements[i];auto& q=e.dim.worldSphere;
                fn(e.info,Point{double(q.center.x),double(q.center.y-q.radius),double(q.center.z)},float(q.radius),float(q.radius*2));}break;
        }
        case COLSHAPE_TRIS: {
            auto* s=reinterpret_cast<ColliderTris*>(c);if(s->count<0 || s->count>128) break;
            for(int i=0;i<s->count;++i) {auto& e=s->elements[i];auto& q=e.dim.vtx;
                float lo=std::min({q[0].y,q[1].y,q[2].y}),hi=std::max({q[0].y,q[1].y,q[2].y});
                fn(e.info,Point{(q[0].x+q[1].x+q[2].x)/3.0,lo,(q[0].z+q[1].z+q[2].z)/3.0},30.0f,std::max(hi-lo,10.0f));}break;
        }
        case COLSHAPE_QUAD: {
            auto* s=reinterpret_cast<ColliderQuad*>(c);auto& q=s->dim.quad;
            float lo=std::min({q[0].y,q[1].y,q[2].y,q[3].y}),hi=std::max({q[0].y,q[1].y,q[2].y,q[3].y});
            fn(s->info,Point{(q[0].x+q[1].x+q[2].x+q[3].x)/4.0,lo,(q[0].z+q[1].z+q[2].z+q[3].z)/4.0},30.0f,std::max(hi-lo,10.0f));break;
        }
    }
}
inline std::vector<proto::ActorRecord> NativeActorRecords(const CollisionCheckContext& ctx,Point player,unsigned world,
        std::unordered_map<Actor*,unsigned>& ids,unsigned& nextId,std::vector<proto::ActorBody>* bodies=nullptr) {
    struct Bounds {Point lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};};
    struct Target {Bounds body,hit;unsigned flags=0;};
    std::map<Actor*,Target> bounds;
    if(bodies) bodies->clear();
    auto add=[&](Collider* c,bool solid) {
        if(!c || !c->actor || !c->actor->update || (solid && !NativeSolidActor(c->actor))) return;
        if(solid && (!(c->ocFlags1&OC1_ON) || !(c->ocFlags1&OC1_TYPE_PLAYER) || (c->ocFlags1&OC1_NO_PUSH))) return;
        // Zelda only implements OC movement overlap for cylinders and joint spheres.
        if(solid && c->shape!=COLSHAPE_CYLINDER && c->shape!=COLSHAPE_JNTSPH) return;
        if(!solid && (!NativeWeaponTarget(c->actor)||!(c->acFlags&AC_ON) || !(c->acFlags&AC_TYPE_PLAYER))) return;
        BodyElements(c,[&](ColliderInfo& info,Point p,float r,float h) {
            if(!(solid?(info.ocElemFlags&OCELEM_ON):(info.bumperFlags&BUMP_ON)) || r<=0 || h<=0) return;
            if(!ValidZeldaPosition(p) || std::hypot(p.x-player.x,p.z-player.z)>32*UnitsPerBlock) return;
            auto& target=bounds[c->actor];target.flags|=solid?proto::kActorSolid:proto::kActorAttackable;
            if(!solid && (info.bumperFlags&BUMP_HOOKABLE)) {
                target.flags|=proto::kActorHookable;
                if(c->actor->flags&ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER)target.flags|=proto::kActorHookPullsPlayer;
            }
            auto& b=solid?target.body:target.hit;
            b.lo={std::min(b.lo.x,p.x-r),std::min(b.lo.y,p.y),std::min(b.lo.z,p.z-r)};
            b.hi={std::max(b.hi.x,p.x+r),std::max(b.hi.y,p.y+h),std::max(b.hi.z,p.z+r)};
            if(solid && bodies && bodies->size()<proto::kMaxActorBodies) {
                auto& id=ids[c->actor];if(!id)id=nextId++;
                auto at=ToMinecraft(p,world);
                // SphVsCylOverlap in OoT also uses horizontal radii and vertical intervals.
                bodies->push_back({id,0,float(at.x),float(at.y),float(at.z),float(r/UnitsPerBlock),float(h/UnitsPerBlock),0});
            }
        });
    };
    for(int i=0;i<ctx.colOCCount;++i) add(ctx.colOC[i],true);
    for(int i=0;i<ctx.colACCount;++i) add(ctx.colAC[i],false);
    std::vector<proto::ActorRecord> result;
    for(const auto& [actor,target]:bounds) {
        if(result.size()>=proto::kMaxActors) break;
        // Combat proxies retain hurt/shield reach without enlarging the physical body.
        const auto& b=(target.flags&proto::kActorAttackable)?target.hit:target.body;
        Point center{(b.lo.x+b.hi.x)/2,b.lo.y,(b.lo.z+b.hi.z)/2};
        if(!ValidZeldaPosition(center) || std::hypot(center.x-player.x,center.z-player.z)>32*UnitsPerBlock) continue;
        auto& id=ids[actor];if(!id)id=nextId++;
        Point p=ToMinecraft(center,world);proto::ActorRecord record{};
        record.formId=id;record.flags=target.flags;
        if(NativeCombatActor(actor)) record.flags|=proto::kActorHostile|proto::kActorInCombat;
        record.x=p.x;record.y=p.y;record.z=p.z;record.yaw=ZeldaYawToMinecraft(actor->shape.rot.y);
        record.width=std::clamp(float(std::max(b.hi.x-b.lo.x,b.hi.z-b.lo.z)/UnitsPerBlock),0.1f,16.0f);
        record.height=std::clamp(float((b.hi.y-b.lo.y)/UnitsPerBlock),0.1f,16.0f);record.healthFrac=1;record.level=1;
        std::snprintf(record.name,sizeof(record.name),NativeCombatActor(actor)?"Zelda enemy %03X":"Zelda NPC %03X",unsigned(actor->id));
        result.push_back(record);
    }
    return result;
}
}
