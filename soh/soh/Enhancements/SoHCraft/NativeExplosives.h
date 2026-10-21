#pragma once
#include "Coordinates.h"
#include <z64.h>
#include <algorithm>
#include <cmath>

namespace sohcraft {
inline bool CarriedExplosiveBody(const Actor& actor) {
    // EnBombf transfers a picked flower to a new params=0 bomb body. Never
    // move the rooted params=-1 plant or its params=1 explosion with Steve.
    return actor.id==ACTOR_EN_BOM || actor.id==ACTOR_EN_BOM_CHU ||
        (actor.id==ACTOR_EN_BOMBF && actor.params==0);
}
inline Actor* HeldExplosive(const Player& player) {
    auto* actor=player.heldActor;
    if(!(player.stateFlags1&PLAYER_STATE1_CARRYING_ACTOR) ||
       (player.stateFlags1&PLAYER_STATE1_GETTING_ITEM) || !actor || !actor->update ||
       actor->parent!=&player.actor || !CarriedExplosiveBody(*actor))return nullptr;
    return actor;
}
inline bool ExplosiveShouldThrow(const Actor& actor,bool crouching) {
    // Bombchus start their own surface movement after Zelda releases them.
    return CarriedExplosiveBody(actor) && actor.id!=ACTOR_EN_BOM_CHU && !crouching;
}
class ExplosiveUseInput {
    bool rightDown=false,captured=false;
public:
    bool Tick(bool down,bool queuedPress,bool canRelease) {
        bool pressed=(down&&!rightDown)||(!down&&queuedPress);
        rightDown=down;
        if(!down)captured=false;
        else if(canRelease)captured=true;
        // Observe presses even before pickup: holding the first use must not
        // become a second press when the native bomb appears in Steve's hands.
        return canRelease&&pressed;
    }
    // Keep this press away from Minecraft after the throw or fuse ends, until
    // release. Otherwise the still-held button can draw another inventory bomb.
    bool Capturing() const {return captured;}
};
inline bool SyncExplosivePose(Player& player,Point feet,float minecraftYaw,double eyeHeight,bool ground=false) {
    auto* actor=HeldExplosive(player);
    if(!actor || !ValidZeldaPosition(feet) || !std::isfinite(minecraftYaw))return false;
    eyeHeight=std::isfinite(eyeHeight)?std::clamp(eyeHeight,0.2,2.5):1.62;
    double angle=-std::remainder(double(minecraftYaw),360.0)*3.141592653589793/180.0;
    // Keep the live OoT actor above Steve's head. Placing starts at his feet;
    // Zelda retains the fuse, release animation, gravity, collision and damage.
    double forward=ground?18.0:0.0;
    actor->world.pos={float(feet.x+std::sin(angle)*forward),
                      float(feet.y+(ground?0.0:eyeHeight*UnitsPerBlock+12.0)),
                      float(feet.z+std::cos(angle)*forward)};
    actor->prevPos=actor->world.pos;
    actor->world.rot.y=actor->shape.rot.y=MinecraftYawToZelda(minecraftYaw);
    return true;
}
}
