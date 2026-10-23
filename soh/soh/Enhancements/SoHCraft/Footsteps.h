#pragma once
#include <cmath>

namespace sohcraft {
// Steve's footsteps use Link's own stepping sound for the ground under him. Minecraft steps once its move
// distance (0.6 per block walked) passes the next whole number, so one step per 1/0.6 block; distance
// covered in the air counts too and the step falls on the next ground contact, as in Minecraft.
struct FootstepCadence {
    static constexpr double StrideBlocks=1.0/0.6;
    static constexpr double TeleportBlocks=2.0; // further than one Minecraft tick of sprint-jumping
    bool initialized=false;
    double lastX=0,lastZ=0,travelled=0;
    void Reset() { *this={}; }
    // Feet in Minecraft blocks, sampled once per Zelda tick. True when a step falls due.
    bool Tick(double x,double z,bool onGround,bool counts) {
        if(!std::isfinite(x) || !std::isfinite(z)) { Reset();return false; }
        double dx=x-lastX,dz=z-lastZ,moved=std::sqrt(dx*dx+dz*dz);
        bool fresh=!initialized;
        initialized=true;lastX=x;lastZ=z;
        if(fresh || !counts || moved>TeleportBlocks) { travelled=0;return false; }
        travelled+=moved;
        if(!onGround || travelled<StrideBlocks) return false;
        travelled=std::fmod(travelled,StrideBlocks);
        return true;
    }
};
// Link's stepping sound takes the walking speed (Zelda units per frame) for its volume and pitch.
inline float FootstepSpeed(bool sprinting,bool sneaking) { return sneaking ? 3.0f : sprinting ? 9.0f : 6.0f; }
}
