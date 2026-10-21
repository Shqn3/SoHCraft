#pragma once
#include "Coordinates.h"
#include <z64.h>
#include <algorithm>
#include <cmath>

namespace sohcraft {
// Player_Draw normally produces these world-space anchors. It is hidden while
// Minecraft drives Link, so Navi, native effects and feet shadows need a pose here.
inline bool SyncPlayerBodyAnchors(Player& player,Point feet,float minecraftYaw,double eyeHeight) {
    if(!ValidZeldaPosition(feet) || !std::isfinite(minecraftYaw)) return false;
    eyeHeight=std::isfinite(eyeHeight) ? std::clamp(eyeHeight,0.2,2.5) : 1.62;
    double headHeight=eyeHeight*UnitsPerBlock;
    double angle=-std::remainder(double(minecraftYaw),360.0)*3.141592653589793/180.0;
    double s=std::sin(angle),c=std::cos(angle);
    auto anchor=[&](double side,double height,double forward=0) {
        return Vec3f{float(feet.x+side*c+forward*s),float(feet.y+height),float(feet.z-side*s+forward*c)};
    };
    auto& actor=player.actor;
    // Keep all cached body points near the replacement body, including the ones
    // used by effects and held-object logic when native model drawing is skipped.
    for(auto& part:player.bodyPartsPos) part=anchor(0,headHeight*0.55);
    player.bodyPartsPos[PLAYER_BODYPART_WAIST]=anchor(0,headHeight*0.48);
    player.bodyPartsPos[PLAYER_BODYPART_TORSO]=anchor(0,headHeight*0.65);
    player.bodyPartsPos[PLAYER_BODYPART_COLLAR]=anchor(0,headHeight*0.82);
    player.bodyPartsPos[PLAYER_BODYPART_HEAD]=anchor(0,headHeight);
    player.bodyPartsPos[PLAYER_BODYPART_HAT]=anchor(0,headHeight+2);
    for(int side=-1;side<=1;side+=2) {
        bool left=side<0;
        player.bodyPartsPos[left?PLAYER_BODYPART_L_THIGH:PLAYER_BODYPART_R_THIGH]=anchor(side*5,headHeight*0.36);
        player.bodyPartsPos[left?PLAYER_BODYPART_L_SHIN:PLAYER_BODYPART_R_SHIN]=anchor(side*5,headHeight*0.18);
        player.bodyPartsPos[left?PLAYER_BODYPART_L_FOOT:PLAYER_BODYPART_R_FOOT]=anchor(side*5,0);
        player.bodyPartsPos[left?PLAYER_BODYPART_L_SHOULDER:PLAYER_BODYPART_R_SHOULDER]=anchor(side*10,headHeight*0.8);
        player.bodyPartsPos[left?PLAYER_BODYPART_L_FOREARM:PLAYER_BODYPART_R_FOREARM]=anchor(side*12,headHeight*0.62);
        player.bodyPartsPos[left?PLAYER_BODYPART_L_HAND:PLAYER_BODYPART_R_HAND]=anchor(side*12,headHeight*0.45);
    }
    actor.shape.feetPos[FOOT_LEFT]=player.bodyPartsPos[PLAYER_BODYPART_L_FOOT];
    actor.shape.feetPos[FOOT_RIGHT]=player.bodyPartsPos[PLAYER_BODYPART_R_FOOT];
    player.leftHandPos=player.bodyPartsPos[PLAYER_BODYPART_L_HAND];
    player.unk_A88=player.bodyPartsPos[PLAYER_BODYPART_WAIST];
    return true;
}
inline bool SyncPlayerAttachment(Player& player,Point feet,float minecraftYaw,double eyeHeight) {
    if(!SyncPlayerBodyAnchors(player,feet,minecraftYaw,eyeHeight)) return false;
    auto& actor=player.actor;
    actor.world.pos={float(feet.x),float(feet.y),float(feet.z)};actor.prevPos=actor.world.pos;
    // Player_UpdateCommon restores prevPos from home.pos before its swept
    // background checks. Keep that history at Steve's feet too, otherwise the
    // engine repeatedly sweeps from an old obstruction/control-handoff position.
    actor.home.pos=actor.world.pos;
    actor.shape.rot.y=MinecraftYawToZelda(float(std::remainder(double(minecraftYaw),360.0)));
    actor.world.rot.y=actor.shape.rot.y;player.yaw=actor.shape.rot.y;
    actor.focus.pos=player.bodyPartsPos[PLAYER_BODYPART_HEAD];actor.focus.rot.y=actor.shape.rot.y;
    player.cylinder.dim.pos={s16(std::lround(feet.x)),s16(std::lround(feet.y)),s16(std::lround(feet.z))};
    // Native animation can leave a world-height offset in this relative field.
    // The replacement body's collider starts at Steve's feet at every altitude.
    player.cylinder.dim.yShift=0;
    player.cylinder.dim.height=s16(std::lround(player.bodyPartsPos[PLAYER_BODYPART_HEAD].y-feet.y+10));
    return true;
}
}
