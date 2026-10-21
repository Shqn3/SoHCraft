#pragma once
#include <cstdint>

namespace sohcraft {
// Hold only a crouch-vault jump while Minecraft acknowledges the modifier.
// A failed attempt replays one ordinary jump, even if Space was already released.
struct VaultJumpInput {
    bool waiting=false, captured=false;
    std::uint64_t deadline=0;
    enum class Poll { None, Attempt, Jump, Cancel };
    void Begin(std::uint64_t now) { waiting=captured=true;deadline=now+180; }
    Poll Tick(std::uint64_t now,bool valid,bool crouched) {
        if(!waiting)return Poll::None;
        if(!valid){waiting=false;return Poll::Cancel;}
        if(crouched){waiting=false;return Poll::Attempt;}
        if(now>=deadline){waiting=captured=false;return Poll::Jump;}
        return Poll::None;
    }
    void Accept() { waiting=false;captured=true; }
    void Reject() { waiting=captured=false; }
    void Release(bool down) { if(!down&&!waiting)captured=false; }
};
}
