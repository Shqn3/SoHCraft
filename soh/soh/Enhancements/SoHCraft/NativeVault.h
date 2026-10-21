#pragma once
#include "VaultMotion.h"
#include <z64.h>
#include <algorithm>
#include <cmath>

namespace sohcraft {
// Reach comes from the same age property used by Player's native ledge probe.
inline bool VaultEligible(const Player& p, bool grounded, bool crouching, bool swimming,
                          bool flying, bool blocking, float lookYaw) {
    if(!p.ageProperties || !p.actor.wallPoly || !grounded || !crouching || swimming || flying || blocking ||
       p.heldActor || (p.stateFlags1&(PLAYER_STATE1_DEAD|PLAYER_STATE1_CARRYING_ACTOR|
                                     PLAYER_STATE1_ON_HORSE|PLAYER_STATE1_IN_WATER)) ||
       p.ledgeClimbType<1 || !std::isfinite(p.yDistToLedge) ||
       p.yDistToLedge<18 || p.yDistToLedge>p.ageProperties->unk_0C ||
       !std::isfinite(p.distToInteractWall) || p.distToInteractWall<0 || p.distToInteractWall>40)
        return false;
    const auto& wall=*p.actor.wallPoly;
    double nx=wall.normal.x/32767.0,nz=wall.normal.z/32767.0;
    double length=std::hypot(nx,nz),angle=lookYaw*3.141592653589793/180;
    return std::abs(wall.normal.y)<600 && length>0.9 &&
           (-std::sin(angle)*-nx+std::cos(angle)*-nz)/length>0.75;
}

inline bool VaultDestination(const Player& p,Point from,double radius,Point& end,double inset=-1) {
    if(!p.actor.wallPoly || !p.ageProperties || !std::isfinite(from.x) ||
       !std::isfinite(from.y) || !std::isfinite(from.z) || radius<=0 || !std::isfinite(radius))return false;
    // Link's native wall radius can push his hidden body away from Steve before
    // the attachment hook runs. Use the actual wall plane and Steve's feet.
    if(std::hypot(from.x-p.actor.world.pos.x,from.z-p.actor.world.pos.z)>18 ||
       std::abs(from.y-p.actor.world.pos.y)>4)return false;
    const auto& wall=*p.actor.wallPoly;
    double nx=wall.normal.x/32767.0,ny=wall.normal.y/32767.0,nz=wall.normal.z/32767.0;
    double length=std::hypot(nx,nz);
    if(length<0.9)return false;
    double distance=(nx*from.x+ny*from.y+nz*from.z+wall.dist)/length;
    double top=p.actor.world.pos.y+p.yDistToLedge;
    if(!std::isfinite(distance) || !std::isfinite(top) || distance<radius-0.5 || distance>40 ||
       top-from.y<18 || top-from.y>p.ageProperties->unk_0C)return false;
    // Prefer the old full-body inset on broad ledges. The caller can try a
    // smaller positive inset for fence tops, then validate actual floor support.
    if(inset==-1)inset=radius+4;
    if(!std::isfinite(inset) || inset<=0)return false;
    double forward=distance+inset;
    end={from.x-forward*nx/length,top,from.z-forward*nz/length};
    return true;
}

}
