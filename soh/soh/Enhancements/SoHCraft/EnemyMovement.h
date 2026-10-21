#pragma once
#include <z64.h>
#include "Coordinates.h"
#include "Protocol.h"
namespace sohcraft {
// Pending impulses precede DAMAGED by one player update. Freeze timers skip
// Player_Update entirely, so neither can be detected solely from action funcs.
inline bool NativeEnemyMovement(const Player& player) {
    return player.actor.freezeTimer > 0 || player.knockbackType != PLAYER_KNOCKBACK_NONE
        || (player.stateFlags1 & PLAYER_STATE1_DAMAGED)
        || (player.stateFlags2 & (PLAYER_STATE2_GRABBED_BY_ENEMY | PLAYER_STATE2_FROZEN));
}
// Lend enemy AI the native climbing flag without entering Link's ladder action.
// Release only our flag; genuine Zelda climbing remains owned by Zelda.
class ClimbingMirror {
    Player* owner = nullptr;
public:
    void Release(Player* current) {
        if (owner == current && current) current->stateFlags1 &= ~PLAYER_STATE1_CLIMBING_LADDER;
        owner = nullptr;
    }
    void Apply(Player& player, bool climbing) {
        Release(&player);
        if (climbing && !(player.stateFlags1 & PLAYER_STATE1_CLIMBING_LADDER)) {
            player.stateFlags1 |= PLAYER_STATE1_CLIMBING_LADDER;
            owner = &player;
        }
    }
};
class EnemyAwareness {
    Point previous{};
    bool ready=false,walking=false;
    double stride=0;
public:
    bool step=false,climbMoving=false;
    void Reset() {ready=walking=step=climbMoving=false;stride=0;}
    void Sample(Point feet,unsigned flags) {
        step=climbMoving=false;
        if(!ValidZeldaPosition(feet)){Reset();return;}
        if(ready) {
            double distance=std::hypot(feet.x-previous.x,feet.z-previous.z);
            climbMoving=std::abs(feet.y-previous.y)>0.1;
            bool moving=(flags&proto::kMcOnGround)&&distance>0.1&&distance<120;
            if(moving) {
                stride+=distance;
                step=!walking||stride>=28;
                if(step)stride=0;
            } else stride=0;
            walking=moving;
        }
        previous=feet;ready=true;
    }
    void Apply(Player& player,unsigned flags) const {
        bool grounded=(flags&proto::kMcOnGround)!=0,climbing=(flags&proto::kMcClimbing)!=0;
        // Enemy scream eligibility must see Minecraft's actual grounded state.
        if(grounded||climbing||(flags&(proto::kMcSwimming|proto::kMcFlying)))
            player.stateFlags1&=~(PLAYER_STATE1_FREEFALL|PLAYER_STATE1_JUMPING);
        else player.stateFlags1|=PLAYER_STATE1_FREEFALL;
        if(step)player.stateFlags2|=PLAYER_STATE2_FOOTSTEP;
        else player.stateFlags2&=~PLAYER_STATE2_FOOTSTEP;
        if(climbing&&!climbMoving)player.stateFlags2|=PLAYER_STATE2_STATIONARY_LADDER;
        else player.stateFlags2&=~PLAYER_STATE2_STATIONARY_LADDER;
    }
};
}
