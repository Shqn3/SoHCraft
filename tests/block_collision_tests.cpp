#include "BlockCollision.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <limits>
using namespace sohcraft;
extern "C" {
s32 DynaPoly_SetBgActor(PlayState*,DynaCollisionContext* dyna,Actor* actor,CollisionHeader* header) {
    dyna->bgActors[0].actor=actor;dyna->bgActors[0].colHeader=header;dyna->bgActorFlags[0]=1;return 0;
}
void DynaPoly_DeleteBgActor(PlayState*,DynaCollisionContext* dyna,s32 id) {dyna->bgActorFlags[id]=2;dyna->bgActors[id].actor=nullptr;}
}
namespace sohcraft {
struct BlockCollisionTest {
static void Packet(BlockCollision& c,std::vector<proto::CollisionBox> boxes) {
    proto::RenSolids h{0,0,0,unsigned(boxes.size())};std::vector<std::uint8_t> data(sizeof(h)+boxes.size()*sizeof(boxes[0]));
    std::memcpy(data.data(),&h,sizeof(h));if(!boxes.empty())std::memcpy(data.data()+sizeof(h),boxes.data(),data.size()-sizeof(h));
    c.Message(proto::kRenCollision,data.data(),data.size());
}
static void Run() {
    BlockCollision c;Packet(c,{{0,0,0,1,1,1},{1,0,0,2,1,1},{0,1,0,1,2,1},{1,1,0,2,2,1}});
    assert(c.Build(0,{0,0,0},4096,8192)==1 && c.header.numPolygons==12);
    assert((c.header.surfaceTypeList[0].data[1]>>17)&1);
    // Verify native wall/floor/ceiling orientation, not only polygon counts.
    unsigned floors=0,ceilings=0,walls=0;
    for(auto poly:c.polygons) {
        auto a=c.vertices[poly.vtxData[0]],b=c.vertices[poly.vtxData[1]],d=c.vertices[poly.vtxData[2]];
        Point ab{double(b.x-a.x),double(b.y-a.y),double(b.z-a.z)},ad{double(d.x-a.x),double(d.y-a.y),double(d.z-a.z)};
        Point n{ab.y*ad.z-ab.z*ad.y,ab.z*ad.x-ab.x*ad.z,ab.x*ad.y-ab.y*ad.x};
        assert(n.x*poly.normal.x+n.y*poly.normal.y+n.z*poly.normal.z>0);
        assert(std::abs(double(poly.normal.x)*a.x/32767+double(poly.normal.y)*a.y/32767+double(poly.normal.z)*a.z/32767+poly.dist)<0.01);
        if(poly.normal.y>0){++floors;assert(a.y==80);}else if(poly.normal.y<0){++ceilings;assert(a.y==0);}else ++walls;
    }
    assert(floors==2 && ceilings==2 && walls==8);
    Packet(c,{{0,0,0,1,0.5f,1},{2,0,0,2.25f,1.5f,0.25f}});assert(c.Build(0,{0,0,0},4096,8192)==2);
    bool slab=false,fence=false;for(auto p:c.vertices){slab|=p.y==20;fence|=p.y==60;}assert(slab && fence);
    auto original=c.sections.size();Packet(c,{{0,0,0,std::numeric_limits<float>::quiet_NaN(),1,1}});assert(c.sections.size()==original);
    assert(c.Build(0,{0,0,0},8,12)==1);
    static PlayState play{};static Player player{};play.actorCtx.actorLists[ACTORCAT_PLAYER].head=&player.actor;
    play.colCtx.dyna.vtxListMax=5120;play.colCtx.dyna.polyListMax=9216;play.colCtx.dyna.polyNodesMax=9216;
    Packet(c,{{0,0,0,1,1,1}});c.Update(&play,0);assert(c.bgId==0 && c.Owns(play.colCtx.dyna.bgActors[0].actor));
    assert(play.colCtx.dyna.bitFlag&DYNAPOLY_INVALIDATE_LOOKUP);assert(c.header.cameraDataList[0].cameraSType==CAM_SET_NONE);
    Packet(c,{});c.Update(&play,0);assert(c.bgId==-1 && play.colCtx.dyna.bgActorFlags[0]==2);
    Packet(c,{{0,0,0,1,1,1}});c.Message(proto::kRenClearAll,nullptr,0);assert(c.sections.empty());c.Clear(&play);
    std::cout<<"PASS: exact block boxes merge without filling gaps; native polygons have outward wall/ceiling and upward floor normals, slabs/fences retain height, dynamic terrain updates/removes safely, native budgets and invalid-packet guards hold\n";
}
};
}
int main(){BlockCollisionTest::Run();}
