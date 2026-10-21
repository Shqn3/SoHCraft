#pragma once
#include "Coordinates.h"
#include <z64.h>
#include <array>
#include <algorithm>
#include <cmath>

namespace sohcraft {
inline constexpr double ShieldForward=18.0, ShieldHalfWidth=24.0;
inline bool ShieldFaces(Point feet,float yaw,Point source) {
    double angle=-double(yaw)*3.141592653589793/180;
    return ValidZeldaPosition(feet) && ValidZeldaPosition(source) && std::isfinite(yaw) &&
        (source.x-feet.x)*std::sin(angle)+(source.z-feet.z)*std::cos(angle)>0;
}
template<size_t N,typename Count>
inline void RemoveShieldCollider(Collider* (&list)[N],Count& count,Collider* shield) {
    auto* end=std::remove(list,list+count,shield);
    std::fill(end,list+count,nullptr);
    count=static_cast<Count>(end-list);
}
inline MtxF ShieldReflectionMatrix(Point feet,float yaw,double eyeHeight) {
    // Native projectiles travel along shieldMf's +Z reversed by half a turn.
    // The hand model's outward face is -Z, so orient that face toward Steve's look.
    double angle=-double(yaw)*3.141592653589793/180+3.141592653589793;
    float s=float(std::sin(angle)),c=float(std::cos(angle));
    MtxF matrix{};matrix.xx=c;matrix.xz=s;matrix.zx=-s;matrix.zz=c;
    matrix.yy=matrix.ww=1;
    matrix.xw=float(feet.x-ShieldForward*s);matrix.yw=float(feet.y+eyeHeight*UnitsPerBlock*0.5);
    matrix.zw=float(feet.z-ShieldForward*c);
    return matrix;
}
inline std::array<Vec3f,4> ShieldGeometry(Point feet,float yaw,double eyeHeight) {
    double angle=-double(yaw)*3.141592653589793/180;
    double s=std::sin(angle),c=std::cos(angle);
    double height=std::clamp(eyeHeight,0.2,2.5)*UnitsPerBlock;
    auto vertex=[&](double side,double y) {
        return Vec3f{float(feet.x+side*c+ShieldForward*s),float(feet.y+y),float(feet.z-side*s+ShieldForward*c)};
    };
    // Same winding/order used by the native hand shield: two triangles across
    // a surface in front of Steve, covering his current native damage cylinder from feet to above the eyes.
    return {vertex(-ShieldHalfWidth,height+10),vertex(ShieldHalfWidth,height+10),
            vertex(-ShieldHalfWidth,0),vertex(ShieldHalfWidth,0)};
}
}
