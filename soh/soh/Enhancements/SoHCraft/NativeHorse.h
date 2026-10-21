#pragma once
#include <z64.h>
#include "Protocol.h"
namespace sohcraft {
inline bool NativeHorseRiding(const Player& player) {
    return (player.stateFlags1&PLAYER_STATE1_ON_HORSE) && player.rideActor
        && player.rideActor->id==ACTOR_EN_HORSE && player.rideActor->update;
}
// Epona consumes the global play input, whereas Link consumes a local copy.
// Keep the action edge until a simulation tick, without repeating held carrots.
struct NativeHorseInput {
    bool actionHeld=false,actionPending=false;
    void Capture(unsigned flags) {
        bool held=(flags&proto::kMcRideAction)!=0;
        actionPending|=held&&!actionHeld;actionHeld=held;
    }
    void Reset() { actionHeld=actionPending=false; }
    void Apply(Input& input,unsigned flags,bool interact,bool mirrored) {
        int x=((flags&proto::kMcRideRight)?1:0)-((flags&proto::kMcRideLeft)?1:0);
        int y=((flags&proto::kMcRideForward)?1:0)-((flags&proto::kMcRideBack)?1:0);
        input.cur.stick_x=input.rel.stick_x=s8(x*60*(mirrored?-1:1));
        input.cur.stick_y=input.rel.stick_y=s8(y*60);
        if(actionHeld || interact)input.cur.button|=BTN_A;
        if(actionPending || interact)input.press.button|=BTN_A;
        actionPending=false;
    }
};
}
