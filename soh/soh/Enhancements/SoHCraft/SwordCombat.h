#pragma once
#include "ZeldaWeapons.h"
#include "Coordinates.h"
#include <cmath>
namespace sohcraft {
inline bool ZeldaSword(unsigned id) {return id==ITEM_SWORD_KOKIRI||id==ITEM_SWORD_MASTER||id==ITEM_SWORD_BGS||id==ITEM_SWORD_KNIFE;}
// EnMThunder takes Player_ActionToMeleeWeapon's order, not inventory ItemID order.
inline unsigned NativeSpinBlade(unsigned id) {return id==ITEM_SWORD_MASTER?1:id==ITEM_SWORD_KOKIRI?2:3;}
inline unsigned SpinDamageFlag(unsigned id,unsigned level) {
    if(level>=3)return id==ITEM_SWORD_KOKIRI?DMG_JUMP_KOKIRI:id==ITEM_SWORD_MASTER?DMG_JUMP_MASTER:DMG_JUMP_GIANT;
    return id==ITEM_SWORD_KOKIRI?DMG_SPIN_KOKIRI:id==ITEM_SWORD_MASTER?DMG_SPIN_MASTER:DMG_SPIN_GIANT;
}
inline double SpinRadius(unsigned level,bool adult) {return (level>=3?4.0:level==2?3.0:2.0)*(adult?68.0:44.0)/72.0;}
inline Vec3s OrbAim(Point from,Point target) {
    double dx=target.x-from.x,dy=target.y-from.y,dz=target.z-from.z;
    return {s16(std::atan2(dy,std::hypot(dx,dz))*32768.0/3.141592653589793),
        s16(std::atan2(dx,dz)*32768.0/3.141592653589793),0};
}
}
