#include "BlockCollision.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
extern "C" {
#include "functions.h"
#include "macros.h"
}
namespace sohcraft {
namespace {
void SolidActorUpdate(Actor*,PlayState*) {}
bool Valid(const proto::CollisionBox& b) {
    const float v[]={b.minX,b.minY,b.minZ,b.maxX,b.maxY,b.maxZ};
    for(float value:v) if(!std::isfinite(value) || value < -2 || value > 18) return false;
    return b.minX<b.maxX && b.minY<b.maxY && b.minZ<b.maxZ;
}
float Low(const proto::CollisionBox& b,int a) { return a==0?b.minX:a==1?b.minY:b.minZ; }
float High(const proto::CollisionBox& b,int a) { return a==0?b.maxX:a==1?b.maxY:b.maxZ; }
void SetHigh(proto::CollisionBox& b,int a,float value) { if(a==0)b.maxX=value;else if(a==1)b.maxY=value;else b.maxZ=value; }
}
void BlockCollision::Message(unsigned type,const std::uint8_t* data,unsigned bytes) {
    if(type==proto::kRenClearAll) { ResetPackets();return; }
    if(type!=proto::kRenCollision || bytes<sizeof(proto::RenSolids)) return;
    proto::RenSolids packet;std::memcpy(&packet,data,sizeof(packet));
    if(packet.count>proto::kMaxCollisionBoxes || bytes!=sizeof(packet)+packet.count*sizeof(proto::CollisionBox)) return;
    auto key=std::tuple{packet.sx,packet.sy,packet.sz};
    if(!packet.count) { sections.erase(key);dirty=true;return; }
    std::vector<proto::CollisionBox> shapes(packet.count);
    std::memcpy(shapes.data(),data+sizeof(packet),shapes.size()*sizeof(shapes[0]));
    if(!std::all_of(shapes.begin(),shapes.end(),Valid)) return;
    sections[key]=std::move(shapes);dirty=true;
}
void BlockCollision::Merge(std::vector<proto::CollisionBox>& boxes) {
    // Merge touching/overlapping boxes only when their other two extents match.
    // The union stays exact for slabs, stairs, fences, doors and full-block walls.
    for(int pass=0;pass<2;++pass) for(int axis=0;axis<3;++axis) {
        int a=(axis+1)%3,b=(axis+2)%3;
        auto key=[&](const auto& p){return std::tuple{Low(p,a),High(p,a),Low(p,b),High(p,b),Low(p,axis),High(p,axis)};};
        std::sort(boxes.begin(),boxes.end(),[&](const auto& x,const auto& y){return key(x)<key(y);});
        size_t out=0;
        for(const auto box:boxes) {
            if(out) {
                auto& prev=boxes[out-1];
                if(Low(prev,a)==Low(box,a) && High(prev,a)==High(box,a) && Low(prev,b)==Low(box,b) && High(prev,b)==High(box,b)
                    && Low(box,axis)<=High(prev,axis)) {SetHigh(prev,axis,std::max(High(prev,axis),High(box,axis)));continue;}
            }
            boxes[out++]=box;
        }
        boxes.resize(out);
    }
}
unsigned BlockCollision::Build(unsigned world,Point player,unsigned vertexBudget,unsigned polyBudget) {
    std::vector<proto::CollisionBox> boxes;
    for(const auto& [key,shapes]:sections) {
        auto [sx,sy,sz]=key;
        for(const auto& shape:shapes) {
            Point lo=ToZelda({double(sx)*16+shape.minX,double(sy)*16+shape.minY,double(sz)*16+shape.minZ},world);
            Point hi=ToZelda({double(sx)*16+shape.maxX,double(sy)*16+shape.maxY,double(sz)*16+shape.maxZ},world);
            if(ValidZeldaPosition(lo) && ValidZeldaPosition(hi)) boxes.push_back({float(lo.x),float(lo.y),float(lo.z),float(hi.x),float(hi.y),float(hi.z)});
        }
    }
    Merge(boxes);
    auto distance=[&](const auto& b){double dx=std::max({double(b.minX)-player.x,player.x-b.maxX,0.0});
        double dy=std::max({double(b.minY)-player.y,player.y-b.maxY,0.0});double dz=std::max({double(b.minZ)-player.z,player.z-b.maxZ,0.0});return dx*dx+dy*dy+dz*dz;};
    std::stable_sort(boxes.begin(),boxes.end(),[&](const auto& a,const auto& b){return distance(a)<distance(b);});
    vertices.clear();polygons.clear();
    std::map<std::tuple<s16,s16,s16>,u16> ids;
    constexpr int faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
    // x is bit 0, y bit 1, z bit 2. Winding points out of each box.
    constexpr Vec3s normals[6]={{-32767,0,0},{32767,0,0},{0,-32767,0},{0,32767,0},{0,0,-32767},{0,0,32767}};
    unsigned accepted=0;
    for(const auto& b:boxes) {
        if(polygons.size()+12>polyBudget) break;
        std::array<Vec3s,8> corners;
        bool nonzero=true;
        for(int i=0;i<8;++i) corners[i]={s16(std::lround((i&1)?b.maxX:b.minX)),s16(std::lround((i&2)?b.maxY:b.minY)),s16(std::lround((i&4)?b.maxZ:b.minZ))};
        nonzero=corners[0].x<corners[7].x && corners[0].y<corners[7].y && corners[0].z<corners[7].z;
        if(!nonzero) continue;
        unsigned needed=0;for(auto p:corners) if(!ids.contains({p.x,p.y,p.z})) ++needed;
        if(vertices.size()+needed>vertexBudget) continue;
        std::array<u16,8> v;
        for(int i=0;i<8;++i) {
            auto p=corners[i];auto [it,added]=ids.try_emplace({p.x,p.y,p.z},u16(vertices.size()));
            if(added) vertices.push_back(p);v[i]=it->second;
        }
        for(int face=0;face<6;++face) for(auto triangle:{std::array{0,1,2},std::array{0,2,3}}) {
            CollisionPoly poly{};poly.normal=normals[face];
            for(int i=0;i<3;++i) poly.vtxData[i]=v[faces[face][triangle[i]]];
            const auto& p=vertices[poly.vtxData[0]];
            poly.dist=s16(-((double(poly.normal.x)*p.x+double(poly.normal.y)*p.y+double(poly.normal.z)*p.z)/32767.0));
            polygons.push_back(poly);
        }
        ++accepted;
    }
    header={};header.minBounds={-32700,-32700,-32700};header.maxBounds={32700,32700,32700};
    header.numVertices=vertices.size();header.vtxList=vertices.data();header.numPolygons=polygons.size();header.polyList=polygons.data();
    surface.data[1]=1u<<17; // Minecraft solids are valid native hookshot anchors.
    header.surfaceTypeList=&surface;header.cameraDataList=&camera;header.cameraDataListLen=1;
    return accepted;
}
void BlockCollision::Detach(PlayState* play) {
    if(owner==play && bgId>=0) DynaPoly_DeleteBgActor(play,&play->colCtx.dyna,bgId);
    bgId=-1;owner=nullptr;
}
void BlockCollision::Clear(PlayState* play) { Detach(play);ResetPackets();vertices.clear();polygons.clear();header={}; }
void BlockCollision::Update(PlayState* play,unsigned world) {
    if(!play || !dirty) return;
    auto& dyna=play->colCtx.dyna;
    unsigned usedVertices=0,usedPolys=0;
    for(int i=0;i<BG_ACTOR_MAX;++i) if((dyna.bgActorFlags[i]&1) && !(dyna.bgActorFlags[i]&2) && dyna.bgActors[i].colHeader && !Owns(dyna.bgActors[i].actor)) {
        usedVertices+=dyna.bgActors[i].colHeader->numVertices;usedPolys+=dyna.bgActors[i].colHeader->numPolygons;
    }
    auto* player=GET_PLAYER(play);if(!player) return;
    auto p=player->actor.world.pos;
    unsigned vBudget=std::min(4096u,unsigned(std::max(0,dyna.vtxListMax-int(usedVertices))));
    unsigned pBudget=std::min(8192u,unsigned(std::max(0,std::min(dyna.polyListMax,dyna.polyNodesMax)-int(usedPolys))));
    Build(world,{p.x,p.y,p.z},vBudget,pBudget);dirty=false;
    if(polygons.empty()) {Detach(play);return;}
    if(bgId<0) {
        actor={};actor.actor.id=-1;actor.actor.category=ACTORCAT_BG;
        actor.actor.scale={1,1,1};actor.actor.update=SolidActorUpdate;actor.actor.colChkInfo.mass=0xFF;
        actor.bgId=bgId=DynaPoly_SetBgActor(play,&dyna,&actor.actor,&header);
        if(bgId>=BG_ACTOR_MAX) {bgId=-1;dirty=true;return;}
        owner=play;
    }
    dyna.bitFlag|=DYNAPOLY_INVALIDATE_LOOKUP;
}
}
