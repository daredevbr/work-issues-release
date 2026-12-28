#include "host/Rest.hpp"
#include "host/Platform.hpp"

namespace wi::host {
u64 clockMinute() {
    for (auto id:{n::CLOCK::GET_CLOCK_YEAR,n::CLOCK::GET_CLOCK_MONTH,
                 n::CLOCK::GET_CLOCK_DAY_OF_MONTH,n::CLOCK::GET_CLOCK_HOURS,
                 n::CLOCK::GET_CLOCK_MINUTES})
        if (!nativeExists(id)) return 0;
    // Do not join yesterday's date to today's time at a rollover or a skip.
    const int minute=invoke<int>(n::CLOCK::GET_CLOCK_MINUTES);
    const int hour=invoke<int>(n::CLOCK::GET_CLOCK_HOURS);
    const int day=invoke<int>(n::CLOCK::GET_CLOCK_DAY_OF_MONTH);
    const int month=invoke<int>(n::CLOCK::GET_CLOCK_MONTH);
    const int year=invoke<int>(n::CLOCK::GET_CLOCK_YEAR);
    if (day!=invoke<int>(n::CLOCK::GET_CLOCK_DAY_OF_MONTH) ||
        hour!=invoke<int>(n::CLOCK::GET_CLOCK_HOURS) ||
        minute!=invoke<int>(n::CLOCK::GET_CLOCK_MINUTES)) return 0;
    return storyMinute(year,month,day,hour,minute);
}
}
