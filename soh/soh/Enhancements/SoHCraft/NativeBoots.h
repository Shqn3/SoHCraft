#pragma once
#include "Protocol.h"
#include <z64.h>
namespace sohcraft {
inline bool MinecraftHoverSupport(const Player& player,unsigned flags) {
    return player.currentBoots==PLAYER_BOOTS_HOVER && (flags&proto::kMcHovering) &&
        !(flags&(proto::kMcDead|proto::kMcSwimming|proto::kMcFlying));
}
}
