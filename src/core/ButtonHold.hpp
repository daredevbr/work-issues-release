#pragma once
#include "core/Types.hpp"

namespace wi {
// Call once per frame with the unscaled game timer. A prompt or a scene
// owns its press, so entering a new one with the button down cannot fire.
template<u32 DurationMs>
class ButtonHold {
    u32 first_{},last_{};
    bool armed_{},holding_{};
public:
    bool update(bool valid,bool down,u32 now) {
        if (!valid) { *this={}; return false; }
        if (!down) { armed_=true; holding_=false; return false; }
        if (!armed_) return false;
        // Do not count unseen input during a pause or a missed frame burst.
        if (holding_ && now-last_>250) { *this={}; return false; }
        if (!holding_) { first_=now; holding_=true; }
        last_=now;
        if (now-first_<DurationMs) return false;
        *this={};
        return true;
    }
};
}
