#pragma once
#include "Coordinates.h"
#include <algorithm>
#include <cmath>

namespace sohcraft {
struct NativeVault {
    bool active=false;
    Point start{},end{};
    double elapsed=0,duration=0,clearance=2;
    float yaw=0,pitch=0;
    unsigned scene=0;
    void Reset(){active=false;elapsed=duration=0;}
    void Begin(Point from,Point to,float lookYaw,float lookPitch,unsigned world) {
        start=from;end=to;yaw=lookYaw;pitch=lookPitch;scene=world;elapsed=0;
        duration=std::clamp(0.28+(to.y-from.y)/220.0,0.35,0.8);active=true;
    }
    static double Ease(double t){t=std::clamp(t,0.0,1.0);return t*t*(3-2*t);}
    Point At(double t) const {
        // Rise on the near side first, move across only above the top, then settle.
        double rise=Ease(t/0.48),across=Ease((t-0.48)/0.42),settle=Ease((t-0.90)/0.10);
        return {start.x+(end.x-start.x)*across,
                start.y+(end.y+clearance-start.y)*rise-clearance*settle,
                start.z+(end.z-start.z)*across};
    }
    Point Position() const {return At(duration>0?elapsed/duration:1);}
    void Advance(double seconds) {
        if(active && std::isfinite(seconds) && seconds>0)elapsed=std::min(duration,elapsed+seconds);
    }
    bool Finished() const {return active && elapsed>=duration;}
};
}
