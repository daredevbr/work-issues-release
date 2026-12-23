#pragma once
#include "provider/Client.hpp"
#include "core/Shift.hpp"
#include <algorithm>

namespace wi::provider {
// The provider confirms playback. The consumer alone decides what counts as
// work. Never infer a fee from a pose, a camera change or a closing command.
template<class Pay,class Count>
void accrue(Shift& shift,const Sample& sample,Pay pay,Count count) {
    const auto& s=sample.status;
    if (!shift.busy() || !sample.confirmed() ||
        (s.stage!=AE_PLAYING && s.stage!=AE_HELD && s.stage!=AE_FINISHED)) return;
    const auto& run=shift.run();
    const bool wasDue=run.kind==Activity::Private && !shift.durationReached();
    // A slow consumer may see multiple confirmed frames at once. Retain the
    // core's per-step bound and settle each credit before issuing another.
    auto left=sample.elapsed;
    do {
        const auto step=std::min(left,500u);
        auto money=shift.observe(run.token,step,true,(s.signals&AE_CLIMAX)!=0);
        if (money) pay(money);
        left-=step;
    } while (left);
    if (wasDue && shift.durationReached()) count(run.guest);
}

inline Stop classify(const Shift& shift,const Sample& sample,bool completionSent) {
    const auto& s=sample.status;
    const auto kind=shift.run().kind;
    if (s.stage==AE_INTERRUPTED) {
        if (s.reason==AE_OCCUPIED) return Stop::Occupied;
        return s.reason==AE_CANCELLED ? Stop::Canceled : Stop::Invalid;
    }
    if (!sample.confirmed()) return Stop::Invalid;
    if (isSocial(kind))
        return s.stage==AE_FINISHED && completionSent && s.reason==AE_GESTURE_DONE &&
               shift.durationReached() ? Stop::Normal : Stop::Invalid;
    if (!sample.voluntary()) return Stop::Invalid;
    if (kind==Activity::Private)
        return s.stage==AE_HELD && shift.durationReached() ? Stop::Normal : Stop::Canceled;
    return s.stage==AE_FINISHED && shift.durationReached() ? Stop::Normal : Stop::Canceled;
}
}
