#pragma once
#include <z64.h>

namespace sohcraft {
inline Actor* HeldCucco(const Player& player) {
    auto* actor=player.heldActor;
    if(!(player.stateFlags1&PLAYER_STATE1_CARRYING_ACTOR) ||
       (player.stateFlags1&(PLAYER_STATE1_GETTING_ITEM|PLAYER_STATE1_DEAD)) ||
       !actor || !actor->update || actor->id!=ACTOR_EN_NIW || actor->parent!=&player.actor)return nullptr;
    return actor;
}
}
