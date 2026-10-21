#pragma once
#include "Protocol.h"
#include <algorithm>
#include <cmath>

namespace sohcraft {
// One Zelda heart is 16 units; one Minecraft heart is 2 health points.
struct SharedHealth {
    unsigned session=0,revision=0;
    int file=-1,lastHealth=-1,lastCapacity=-1;
    double consumed=0,remainder=0;
    void Begin(int nextFile) {
        file=nextFile;if(++session==0) ++session;
        revision=0;lastHealth=lastCapacity=-1;consumed=remainder=0;
    }
    int Import(int health,int capacity,const proto::McState& mc) {
        if(mc.healthSession!=session || !mc.healthRevision || !std::isfinite(mc.healthDelta)) return health;
        // Minecraft contributes damage only. Zelda pickups, fairies and
        // potions own healing, including when an older client sends a gain.
        double units=std::min(0.0,mc.healthDelta-consumed)*8+remainder;
        consumed=mc.healthDelta;
        int change=int(std::round(std::clamp(units,-4096.0,4096.0)));
        remainder=units-change;
        int result=std::clamp(health+change,0,capacity);
        if(result==0 || result==capacity) remainder=0;
        // Healing ticks must not resurrect a player while Zelda handles death.
        return health<=0 ? 0 : result;
    }
    void Export(int health,int capacity,proto::SkyState& sky) {
        if(health!=lastHealth || capacity!=lastCapacity || !revision) {
            if(++revision==0) ++revision;
            lastHealth=health;lastCapacity=capacity;
        }
        sky.health=float(health)/8;sky.maxHealth=float(capacity)/8;
        sky.healthSession=session;sky.healthRevision=revision;
        sky.healthDeltaBaseline=consumed;
    }
};
}
