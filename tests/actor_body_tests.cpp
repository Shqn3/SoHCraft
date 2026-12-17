#include "ActorBodies.h"
#include <cassert>
#include <iostream>
using namespace sohcraft;
static void Update(Actor*,PlayState*) {}
int main() {
    static Actor npc{},enemy{};npc.id=1;npc.category=ACTORCAT_NPC;npc.update=Update;
    enemy.id=2;enemy.category=ACTORCAT_ENEMY;enemy.update=Update;
    ColliderCylinder body{};body.base.actor=&npc;body.base.shape=COLSHAPE_CYLINDER;
    body.base.ocFlags1=OC1_ON|OC1_TYPE_PLAYER;body.info.ocElemFlags=OCELEM_ON;
    body.dim.radius=20;body.dim.height=60;body.dim.pos={80,10,120};
    ColliderCylinder hurt=body;hurt.base.actor=&enemy;hurt.base.acFlags=AC_ON|AC_TYPE_PLAYER;hurt.info.bumperFlags=BUMP_ON;
    CollisionCheckContext ctx{};ctx.colOCCount=2;ctx.colOC[0]=&body.base;ctx.colOC[1]=&hurt.base;
    ctx.colACCount=1;ctx.colAC[0]=&hurt.base;
    std::unordered_map<Actor*,unsigned> ids;unsigned next=1;
    auto records=NativeActorRecords(ctx,{0,0,0},0,ids,next);assert(records.size()==2);
    for(auto r:records) {
        assert(r.flags&proto::kActorSolid);assert(r.width==1 && r.height==1.5f && r.x==2 && r.y==0.25f && r.z==3);
        if(r.flags&proto::kActorHostile) assert(r.flags&proto::kActorAttackable);
        else assert(!(r.flags&proto::kActorAttackable));
    }
    auto oldId=ids[&npc];NativeActorRecords(ctx,{0,0,0},0,ids,next);assert(ids[&npc]==oldId);
    body.base.ocFlags1|=OC1_NO_PUSH;records=NativeActorRecords(ctx,{0,0,0},0,ids,next);assert(records.size()==1);
    hurt.base.ocFlags1=0;records=NativeActorRecords(ctx,{0,0,0},0,ids,next);assert(records.size()==1 && !(records[0].flags&proto::kActorSolid));
    enemy.update=nullptr;assert(NativeActorRecords(ctx,{0,0,0},0,ids,next).empty());
    npc.update=nullptr;assert(!NativeBodyActor(&npc));assert(!NativeBodyActor(nullptr));
    // Scheduling Gold Skulltulas as NPCs must not remove their native damage target.
    npc.update=Update;npc.id=ACTOR_EN_SW;npc.params=0x2001;npc.flags=ACTOR_FLAG_HOSTILE;
    body.base.ocFlags1=0;body.base.acFlags=AC_ON|AC_TYPE_PLAYER;body.info.bumperFlags=BUMP_ON;
    ctx.colACCount=1;ctx.colAC[0]=&body.base;
    records=NativeActorRecords(ctx,{0,0,0},0,ids,next);
    assert(records.size()==1 && (records[0].flags&proto::kActorAttackable) && (records[0].flags&proto::kActorHostile));
    npc.id=ACTOR_EN_HEISHI2;assert(!NativeCombatActor(&npc));
    assert(NativeActorRecords(ctx,{0,0,0},0,ids,next).empty());
    npc.id=ACTOR_EN_SW;npc.flags=0;assert(!NativeCombatActor(&npc));
    npc.flags=ACTOR_FLAG_HOSTILE;npc.update=nullptr;assert(!NativeCombatActor(&npc));
    // The Club Moblin has a 45-unit OC cylinder; an unrelated AC shield must not enlarge it.
    enemy.update=Update;enemy.id=ACTOR_EN_MB;
    hurt.dim.radius=45;hurt.dim.height=170;hurt.dim.pos={0,0,0};
    hurt.base.ocFlags1=OC1_ON|OC1_TYPE_PLAYER;
    ColliderCylinder shield=hurt;shield.dim.radius=120;shield.dim.pos={0,0,150};
    shield.base.ocFlags1=0;shield.base.acFlags|=AC_HARD;
    shield.info.bumperFlags|=BUMP_HOOKABLE;
    ctx.colOCCount=1;ctx.colOC[0]=&hurt.base;ctx.colACCount=2;ctx.colAC[0]=&hurt.base;ctx.colAC[1]=&shield.base;
    std::vector<proto::ActorBody> bodies;
    records=NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);
    assert(records.size()==1 && bodies.size()==1);
    assert(bodies[0].radius==1.125f && bodies[0].height==4.25f && bodies[0].x==0 && bodies[0].z==0);
    assert(records[0].width>2.25f && (records[0].flags&proto::kActorHookable));
    assert(!(records[0].flags&proto::kActorHookPullsPlayer)); // Moblin shield receives hits, never pulls Steve.
    enemy.flags=ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
    records=NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);
    assert(records[0].flags&proto::kActorHookPullsPlayer);
    enemy.flags=ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR;
    records=NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);
    assert(!(records[0].flags&proto::kActorHookPullsPlayer)); // Token retrieval never pulls the player.
    enemy.flags=0;enemy.id=ACTOR_EN_SW;enemy.category=ACTORCAT_NPC;
    enemy.params=0x2001;enemy.flags=ACTOR_FLAG_HOSTILE;
    records=NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);
    assert((records[0].flags&proto::kActorHookable)&&!(records[0].flags&proto::kActorHookPullsPlayer));
    enemy.id=ACTOR_EN_MB;enemy.category=ACTORCAT_ENEMY;enemy.flags=0;
    assert(records[0].formId==bodies[0].formId && records[0].formId==ids[&enemy]);
    // Preserve each joint sphere rather than filling the empty gap between limbs.
    ColliderJntSph joint{};ColliderJntSphElement elements[2]{};
    joint.base=hurt.base;joint.base.shape=COLSHAPE_JNTSPH;joint.count=2;joint.elements=elements;
    elements[0].info.ocElemFlags=elements[1].info.ocElemFlags=OCELEM_ON;
    elements[0].dim.worldSphere={{-60,20,0},20};elements[1].dim.worldSphere={{60,20,0},20};
    ctx.colOC[0]=&joint.base;
    records=NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);
    assert(bodies.size()==2 && bodies[0].x==-1.5f && bodies[1].x==1.5f);
    assert(bodies[0].radius==0.5f && bodies[0].height==1 && bodies[0].y==0);
    elements[0].info.ocElemFlags=0;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.size()==1);
    joint.base.ocFlags1|=OC1_NO_PUSH;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.empty());
    ctx.colOCCount=ctx.colACCount=0;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.empty());
    // Resting rocks, boulders, pots and bushes push Link through OC, so they are bodies too.
    static Actor rock{};rock.id=ACTOR_EN_ISHI;rock.category=ACTORCAT_PROP;rock.update=Update;
    rock.colChkInfo.mass=MASS_IMMOVABLE;
    ColliderCylinder stone{};stone.base.actor=&rock;stone.base.shape=COLSHAPE_CYLINDER;
    stone.base.ocFlags1=OC1_ON|OC1_TYPE_ALL;stone.info.ocElemFlags=OCELEM_ON;
    stone.base.acFlags=AC_ON|AC_HARD|AC_TYPE_PLAYER;stone.info.bumperFlags=BUMP_ON;
    stone.dim.radius=10;stone.dim.height=18;stone.dim.yShift=-2;stone.dim.pos={40,2,80};
    ctx.colOCCount=1;ctx.colOC[0]=&stone.base;ctx.colACCount=1;ctx.colAC[0]=&stone.base;
    records=NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);
    assert(NativeSolidProp(&rock) && NativeSolidActor(&rock) && !NativeBodyActor(&rock));
    assert(bodies.size()==1 && bodies[0].x==1 && bodies[0].z==2 && bodies[0].y==0 && bodies[0].radius==0.25f && bodies[0].height==0.45f);
    assert(records.size()==1 && (records[0].flags&proto::kActorSolid) && (records[0].flags&proto::kActorAttackable));
    assert(!(records[0].flags&proto::kActorHostile));
    // Carried, thrown, light or non-prop actors are not walls.
    rock.parent=&npc;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.empty());
    rock.parent=nullptr;rock.speedXZ=12;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.empty());
    rock.speedXZ=0;rock.velocity.y=-6;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.empty());
    rock.velocity.y=0;rock.colChkInfo.mass=50;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.empty());
    rock.colChkInfo.mass=MASS_IMMOVABLE;rock.category=ACTORCAT_EXPLOSIVE;assert(!NativeSolidActor(&rock));
    NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.empty());
    rock.category=ACTORCAT_PROP;NativeActorRecords(ctx,{0,0,0},0,ids,next,&bodies);assert(bodies.size()==1);
    std::cout<<"PASS: resting immovable props (rocks, boulders, pots, bushes) are solid bodies; carried, thrown, falling, movable and explosive actors are not\n";
    std::cout<<"PASS: Club Moblin movement keeps the exact 45-unit native radius, shields/hurtboxes remain combat-only, joint bodies stay separate and removal clears physical bodies\n";
    std::cout<<"PASS: Gold Skulltulas remain attackable despite NPC scheduling; friendly NPCs are protected; NPC bodies are solid without attack targets, enemies have independent body/hit flags, non-pushing/disabled/dead colliders are excluded, body centers and dimensions use native collision data\n";
}
