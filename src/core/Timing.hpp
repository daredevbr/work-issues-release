#pragma once
#include "core/Types.hpp"

namespace wi::technical {
// Deadlines for responses, independent of confirmed activity time and the
// provider lease. A retry shares the original operation's remaining budget.
inline constexpr u32 streamMs=13000, returnMs=15000, layerMs=5500,
                     recoatMs=7500, sceneMs=30000;
constexpr u32 advance(u32 used,u32 delta,u32 limit) {
    return used>=limit || delta>=limit-used ? limit : used+delta;
}
}
