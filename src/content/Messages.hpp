#pragma once

#include <array>
#include <span>
#include <string_view>

namespace wi::messages {
// Each entry is authored in both locales. The three beats correspond to
// the three stages already recorded by WI01/WI02 in earlier releases.
struct Line { bool self; std::string_view key; };
inline constexpr std::array boobie{
    Line{false,"invite.1"}, Line{true,"invite.2"}, Line{false,"invite.3"},
    Line{true,"invite.4"}, Line{false,"invite.5"}, Line{true,"invite.6"}, Line{false,"invite.7"},
    Line{true,"invite.8"}, Line{false,"invite.9"}, Line{true,"invite.10"}, Line{false,"invite.11"}
};
inline constexpr std::array<size_t,4> ends{0,3,7,boobie.size()};
inline std::span<const Line> beat(size_t index) {
    if (index>=ends.size()-1) return {};
    return std::span<const Line>(boobie).subspan(ends[index],ends[index+1]-ends[index]);
}
}
