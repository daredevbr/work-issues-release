#pragma once
#include "core/Types.hpp"
#include <array>

namespace wi::host::art {
inline constexpr u32 side=96;
using Pixels=std::array<std::uint8_t,side*side*4>;
const Pixels& shortcutIcon();
}
