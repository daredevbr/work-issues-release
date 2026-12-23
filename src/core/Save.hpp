#pragma once

#include "Types.hpp"
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace wi {
// Separate VISE key. A completed WI01/WI02 with no such key was already
// eligible for QoS in a previous release, regardless of read receipts.
enum class Introduction { Legacy, Waiting, Opened };
inline bool qosAvailable(bool invited, std::optional<Introduction> introduction) {
    return invited && introduction && *introduction!=Introduction::Waiting;
}
// A recovery record contains only wardrobe keys and the player's model.
// Never persist a live ped handle or a payment token across a world load.
struct Piece {
    u64 key{};
    u32 variant{}, category{};
    constexpr u32 item() const { return static_cast<u32>(key); }
    bool operator==(const Piece&) const = default;
};
constexpr size_t maxPieces = 96;
struct Save {
    std::uint8_t messages{};
    u64 model{};
    std::vector<Piece> street;
    // Auto inherits the INI default, normally the game's current language.
    Language language{Language::Auto};
    bool invited() const { return messages == 3; }
    bool recovering() const { return model != 0; }
    bool operator==(const Save&) const = default;
};

std::string encode(const Save& save);
std::optional<Save> decode(std::string_view bytes);

struct Readback {
    bool known{};
    u64 generation{};
    Save save{};
};
}
