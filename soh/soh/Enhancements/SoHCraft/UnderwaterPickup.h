#pragma once
#include <z64.h>
#include "Coordinates.h"

namespace sohcraft {
// The thrown cutscene props are not collectibles. Retain the water actor's
// original offer range; swimming at the surface must not collect it remotely.
inline bool UnderwaterOcarinaInRange(const Actor& actor, Point feet) {
    Point item{actor.world.pos.x,actor.world.pos.y,actor.world.pos.z};
    return actor.id==ACTOR_ITEM_OCARINA && actor.params==3 && actor.update && actor.draw && !actor.parent
        && ValidZeldaPosition(feet) && ValidZeldaPosition(item)
        && std::hypot(feet.x-item.x,feet.z-item.z)<30.0 && std::abs(feet.y-item.y)<50.0;
}
inline bool UnderwaterPickupSubmerged(Point feet, double eyeHeight, double surface) {
    return ValidZeldaPosition(feet) && std::isfinite(eyeHeight) && eyeHeight>0
        && std::isfinite(surface) && feet.y+eyeHeight*UnitsPerBlock<surface;
}
}
