#include "PlayerAttachment.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace sohcraft;
static bool near(float a,double b) { return std::abs(a-b)<0.001; }
int main() {
    static Player player{};
    for(auto& part:player.bodyPartsPos) part={-1000,-1000,-1000};
    player.actor.shape.feetPos[0]=player.actor.shape.feetPos[1]={-1000,-1000,-1000};
    assert(SyncPlayerAttachment(player,{0,10,20},0,1.62));
    assert(near(player.actor.focus.pos.y,74.8));
    assert(near(player.bodyPartsPos[PLAYER_BODYPART_HAT].y,76.8));
    assert(near(player.actor.shape.feetPos[FOOT_LEFT].x,-5));
    assert(near(player.actor.shape.feetPos[FOOT_RIGHT].x,5));
    // Walk/teleport and turn without drawing Link's skeleton: every dependent
    // attachment, his focus, and his damage cylinder must leave the old location.
    assert(SyncPlayerAttachment(player,{100,40,-80},90,1.62));
    assert(near(player.actor.world.pos.x,100) && near(player.actor.prevPos.z,-80));
    assert(near(player.actor.home.pos.x,100) && near(player.actor.home.pos.y,40) && near(player.actor.home.pos.z,-80));
    // Reproduce Player_UpdateCommon's restore before its background checks. A
    // stale native correction must not become the next sweep's starting point.
    player.actor.home.pos={1661,395,1450};
    assert(SyncPlayerAttachment(player,{-2451,138,1062},90,1.62));
    player.actor.prevPos=player.actor.home.pos;
    assert(near(player.actor.prevPos.x,-2451) && near(player.actor.prevPos.y,138) && near(player.actor.prevPos.z,1062));
    // Native-owned movement only refreshes body anchors and retains its history.
    auto nativeHome=player.actor.home.pos;
    assert(SyncPlayerBodyAnchors(player,{0,0,0},0,1.62));
    assert(near(player.actor.home.pos.x,nativeHome.x) && near(player.actor.world.pos.x,-2451));
    assert(SyncPlayerAttachment(player,{100,40,-80},90,1.62));
    assert(player.yaw==MinecraftYawToZelda(90));
    for(auto part:player.bodyPartsPos) {
        assert(std::abs(part.x-100)<15 && std::abs(part.z+80)<15);
        assert(part.y>=40 && part.y<110);
    }
    assert(near(player.actor.shape.feetPos[FOOT_LEFT].x,100));
    assert(near(player.actor.shape.feetPos[FOOT_LEFT].z,-85));
    assert(near(player.actor.shape.feetPos[FOOT_RIGHT].z,-75));
    assert(near(player.leftHandPos.z,player.bodyPartsPos[PLAYER_BODYPART_L_HAND].z));
    assert(player.cylinder.dim.pos.x==100 && player.cylinder.dim.pos.y==40 && player.cylinder.dim.pos.z==-80);
    assert(player.cylinder.dim.yShift==0 && player.cylinder.dim.height==75);
    player.cylinder.dim.yShift=-731;
    assert(SyncPlayerAttachment(player,{91,-731,-42},0,0.93));
    assert(player.cylinder.dim.pos.y==-731 && player.cylinder.dim.yShift==0 && player.cylinder.dim.height==47);
    assert(SyncPlayerAttachment(player,{91,1200,-42},0,1.43));
    assert(player.cylinder.dim.pos.y==1200 && player.cylinder.dim.yShift==0 && player.cylinder.dim.height==67);
    assert(SyncPlayerAttachment(player,{100,40,-80},90,1.27));
    assert(near(player.actor.focus.pos.y,90.8)); // crouched Minecraft head, independent of Link's age
    auto saved=player.actor.world.pos;
    auto nan=std::numeric_limits<double>::quiet_NaN();
    assert(!SyncPlayerAttachment(player,{nan,40,-80},90,1.62));
    assert(!SyncPlayerAttachment(player,{100,40,-80},float(nan),1.62));
    assert(near(player.actor.world.pos.x,saved.x));
    assert(SyncPlayerAttachment(player,{-30,0,10},3600,nan));
    assert(near(player.actor.focus.pos.y,64.8) && player.actor.world.rot.y==0);
    std::cout<<"PASS: moving and turning Link updates Navi's head/hat, feet shadows, all body anchors, focus and damage cylinder; crouch height and invalid-state guards\n";
}
