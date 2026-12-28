#pragma once
#include "provider/Client.hpp"
#include "core/Shift.hpp"
#include <algorithm>

namespace wi::provider {
// Only for a held trial whose RELEASE was accepted on the original ticket.
// Client::observe already verifies generation, ticket, request and time.
enum class ReturnStatus { Waiting, Restored, Unverified, Refused };
inline ReturnStatus released(const Sample& sample,u32 placeId,bool& closing) {
    const auto& s=sample.status;
    if (!placeId || s.placeId!=placeId) return ReturnStatus::Refused;
    if (s.stage==AE_CLOSING) {
        closing=true;
        return ReturnStatus::Waiting;
    }
    if (s.stage==AE_HELD && !closing) return ReturnStatus::Waiting;
    if (s.stage==AE_INTERRUPTED && s.reason==AE_CANCELLED) return ReturnStatus::Restored;
    // Only used after our successful RELEASE of the voluntarily held trial.
    // An incomplete return is permission to inspect, never proof of arrival.
    if (s.stage==AE_INTERRUPTED && s.reason==AE_RETURN_UNVERIFIED) return ReturnStatus::Unverified;
    return ReturnStatus::Refused;
}

// The provider confirms playback. The consumer alone decides what counts as
// work. Never infer a fee from a pose, a camera change or a closing command.
template<class Pay,class Count>
void accrue(Shift& shift,const Sample& sample,Pay pay,Count count) {
    const auto& s=sample.status;
    if (!shift.busy() || !sample.confirmed() ||
        (s.stage!=AE_PLAYING && s.stage!=AE_HELD && s.stage!=AE_FINISHED)) return;
    const auto& run=shift.run();
    if (run.kind==Activity::Pair) {
        const bool playing=s.stage==AE_PLAYING && (s.signals&AE_FOCUSED);
        const bool ended=s.stage==AE_FINISHED && sample.voluntary();
        // The final slice is provisional through CLOSING. A failed return
        // never earns that slice. Re-reading the same sample is harmless.
        if ((!playing && !ended) || s.activeMs<run.activeMs ||
            s.activeMs-run.activeMs!=sample.elapsed || sample.elapsed>AE_LEASE_MS) return;
    }
    bool wasDue=run.kind==Activity::Private && !shift.durationReached();
    // A slow consumer may see multiple confirmed frames at once. Retain the
    // core's per-step bound and settle each credit before issuing another.
    auto left=sample.elapsed;
    do {
        const auto step=std::min(left,500u);
        auto money=shift.observe(run.token,step,true,(s.signals&AE_CLIMAX)!=0);
        if (money) pay(money);
        if (wasDue && shift.durationReached()) {
            wasDue=false;
            count(run.guest);
        }
        left-=step;
    } while (left);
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
