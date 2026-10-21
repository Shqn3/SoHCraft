#pragma once
#include <algorithm>
#include <cmath>

namespace sohcraft {
// Retain the Minecraft jump's peak for native landing effects and background
// actors (the Deku Tree web updates before Player on the following Zelda tick).
struct FallMotion {
    bool initialized=false,grounded=true,landed=false;
    double peak=0,distance=0;
    int landingTicks=0;
    void Reset() { *this={}; }
    void Tick(double y,bool onGround,bool supported) {
        landed=false;
        if(!std::isfinite(y)) { Reset();return; }
        if(!initialized || supported) {
            initialized=true;grounded=onGround;peak=y;distance=0;landingTicks=0;return;
        }
        if(!onGround) {
            peak=std::max(peak,y);distance=std::max(0.0,peak-y);grounded=false;landingTicks=0;
        } else if(!grounded) {
            distance=std::max(0.0,peak-y);landed=true;landingTicks=2;grounded=true;peak=y;
        } else {
            peak=y;
            if(landingTicks>0) --landingTicks;
            else distance=0;
        }
    }
};
}
