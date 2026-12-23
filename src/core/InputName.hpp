#pragma once

#include "core/Types.hpp"
#include <string_view>

namespace wi::input {
constexpr u32 joaat(std::string_view name) {
    u32 value{};
    for (const unsigned char c : name) {
        value += (c >= 'A' && c <= 'Z') ? c + 32 : c;
        value += value << 10;
        value ^= value >> 6;
    }
    value += value << 3;
    value ^= value >> 11;
    return value + (value << 15);
}

}
