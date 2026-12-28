#pragma once

#include "Types.hpp"
#include <chrono>

namespace wi {
// VISE 1.1.0 docs/re-deep/weather-time-water-1.0.2.1.md §2.1.
// Calendar months start at zero. Minute zero denotes an unavailable clock.
constexpr u64 storyMinute(int year,int month,int day,int hour,int minute) {
    if (year<1970 || year>2499 || month<0 || month>11 || day<1 || day>31 ||
        hour<0 || hour>23 || minute<0 || minute>59) return 0;
    const auto date=std::chrono::year{year}/(month+1)/day;
    if (!date.ok()) return 0;
    const auto days=std::chrono::sys_days{date}.time_since_epoch().count();
    return 1+u64(days)*1440+u64(hour)*60+u64(minute);
}
inline constexpr u64 maxStoryMinute=storyMinute(2499,11,31,23,59);
}
