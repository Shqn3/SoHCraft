#pragma once
#include <z64.h>
#include <cmath>
namespace sohcraft {
inline bool NativeTraversal(const Player& player) {
    return (player.stateFlags2&(PLAYER_STATE2_GRABBING_DYNAPOLY|PLAYER_STATE2_MOVING_DYNAPOLY|PLAYER_STATE2_CRAWLING))!=0;
}
// G toggles the grab so movement keys can operate the native object reliably.
struct NativeGrabLatch {
    bool grabbing=false,held=false;
    bool Tick(bool nowGrabbing,bool pressed) {
        if(!nowGrabbing) {grabbing=held=false;return false;}
        if(!grabbing) {grabbing=held=true;}
        else if(pressed) held=false;
        return held;
    }
    void Reset() {grabbing=held=false;}
};
// Preserve a quick display-frame tap until Zelda's slower player tick consumes it.
struct NativeTraversalKeys {
    int pending=0;
    void Capture(int direction) { if(direction) pending=direction; }
    int Consume(int held) { int result=held ? held : pending; pending=0;return result; }
    void Reset() {pending=0;}
};
struct TraversalStick {s8 x=0,y=0;};
// Push along the object's facing regardless of the native camera's angle.
inline TraversalStick NativeTraversalStick(bool crawling,s16 facing,s16 cameraYaw,int direction,bool mirrored=false) {
    if(crawling) return {0,static_cast<s8>(direction*60)};
    double delta=static_cast<s16>(facing-cameraYaw)*3.141592653589793/32768.0;
    return {static_cast<s8>(std::lround(-std::sin(delta)*direction*60*(mirrored?-1:1))),
            static_cast<s8>(std::lround(std::cos(delta)*direction*60))};
}
}
