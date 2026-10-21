#pragma once
#include "Coordinates.h"
#include <z64.h>
namespace sohcraft {
// The original projectiles retain their native timers, speed, collision and
// target rules. Only their launch frame follows Steve's eye and crosshair.
inline Point ToolLaunchPoint(Point feet,double eyeHeight,float yaw,float pitch) {
    constexpr double rad=3.141592653589793/180;
    return {feet.x-8*std::sin(yaw*rad)*std::cos(pitch*rad),
            feet.y+eyeHeight*UnitsPerBlock-8*std::sin(pitch*rad),
            feet.z+8*std::cos(yaw*rad)*std::cos(pitch*rad)};
}
// Visual tether only: never move the native hook's collision/pull endpoint.
// Express the hand offset in camera space so looking up/down keeps it below
// and to the right of the first-person view at either player size.
inline Point ToolHandPoint(Point feet,double eyeHeight,float yaw,float pitch) {
    constexpr double rad=3.141592653589793/180;
    double y=yaw*rad,p=pitch*rad,scale=eyeHeight/1.62;
    double right=11*scale,down=14*scale,forward=8*scale;
    return {feet.x-right*std::cos(y)+down*std::sin(y)*std::sin(p)-forward*std::sin(y)*std::cos(p),
            feet.y+eyeHeight*UnitsPerBlock-down*std::cos(p)-forward*std::sin(p),
            feet.z-right*std::sin(y)-down*std::cos(y)*std::sin(p)+forward*std::cos(y)*std::cos(p)};
}
inline bool HookTipVisible(bool held,bool firstPerson,Point tip,Point eye) {
    if(held)return false;
    double x=tip.x-eye.x,y=tip.y-eye.y,z=tip.z-eye.z;
    return !firstPerson || x*x+y*y+z*z>=48*48;
}
}

namespace sohcraft {
inline bool NativeHookPull(const Player& p) {
    return (p.stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT)
        || (p.actor.parent && p.actor.parent->id==ACTOR_ARMS_HOOK && p.actor.parent->update);
}
// Retain Zelda ownership from a real grapple through its native fall/climb.
// A brief grounded ledge approach lets the original delayed step-up run.
struct HookRecovery {
    bool active=false;int approachTicks=0;
    void Reset(){active=false;approachTicks=0;}
    void Tick(bool pull,bool recovery,bool ledgeApproach,bool interrupted) {
        if(interrupted){Reset();return;}
        if(pull){active=true;approachTicks=0;return;}
        if(!active)return;
        if(recovery){approachTicks=0;return;}
        if(!ledgeApproach || ++approachTicks>8)Reset();
    }
};
}
