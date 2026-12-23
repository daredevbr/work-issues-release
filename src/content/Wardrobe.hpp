#pragma once

#include "core/Save.hpp"
#include "core/Career.hpp"
#include <algorithm>
#include <array>
#include <random>
#include <span>

namespace wi::wardrobe {
constexpr u32 basePack = 0x44E21C90;

struct Look {
    u32 top, bottom, shoes;
    u32 overlay{}, necklace{}; // Zero means this set has no such piece.

    constexpr bool contains(u32 item) const {
        return item && (item==top || item==bottom || item==shoes || item==overlay || item==necklace);
    }
};

// Seven combinations observed on club performers, plus the original skirt
// set. Only garment IDs are borrowed, never body or face data.
// A fixed allowlist works even when the floor hasn't streamed at reception.
// Each top is also a stable ID for the last outfit in a story save.
constexpr u32 choker=0x932B8C0A;
inline constexpr std::array looks{
    Look{0xE97CCF51,0x2CB86184,0xB9871841,0x93347FF9,choker},
    Look{0xEA6DAEF8,0x7B417529,0x8FFCDE83,0x4FFB4EB0,choker},
    Look{0x8B88A76E,0x80E30188,0xE9B15995,0xF05984F3},
    Look{0xF0B036FD,0x28EC9D87,0x29943FC5,0,choker},
    Look{0xF7BA6BCC,0xD4EB5470,0xB9871841,0,choker},
    Look{0xC44CDB3B,0xEBB43DA9,0x0C3EBF17,0,choker},
    Look{0xC1F757B2,0x096894DA,0x56F19DF2},
    Look{0xA60BCE23,0xD4EB5470,0xFB74931B,0xAC75D41A,0x5981B546}
};
// The 0.1.5 set is also the streaming fallback and part of save recovery.
inline constexpr const Look& classic=looks.back();

// Observed combinations worn by the two Nine1Nine performer models.
// Accessories are optional. Incompatible body and makeup slots stay out.
inline constexpr std::array nineLooks{
    Look{0x94818A81,0xC5AF67C2,0xEE231CC2,0,0x7B862DF9},
    Look{0xDAB3698B,0x69E5A35B,0xEE231CC2,0,0x122A99CB},
    Look{0x68C4C52A,0x40E3577F,0xD4216AAC,0,0x82E23C37},
    Look{0xB1E96DB4,0x0021373E,0xD4216AAC,0,0x1EF2E897},
    Look{0xEEA16A0E,0x5258DD27,0xB9871841,0,0x43C91C22},
    Look{0xCA68F99B,0xB4FBAB2E,0x8EB2EFD8,0,0xF3F9C0ED},
    Look{0x0CAEA199,0xD4EB5470,0x11FE2CA2,0,0xDA7AB63A},
    Look{0xE740F31E,0x2E0EE322,0x31A0AA03,0,0x319FB192}
};

// Delights, s_f_x_pg_stripclubdancers_00 on a normal business night.
// Use only the compatible footwear category. Do not copy the performers'
// body, hair or makeup. The first set includes its removable skirt.
inline constexpr std::array delightsLooks{
    Look{0x0467553B,0x1B04FCFE,0x32ECC450,0x93347FF9,choker},
    Look{0x662D9BF7,0x191C995C,0x17CC80D4,0,choker},
    Look{0xE6FCBD28,0xB0B84E8B,0xEE231CC2},
    Look{0x43972F76,0xA75A80DF,0x11FE2CA2,0,0x5981B546},
    Look{0xA03B91F9,0xEB04F1EF,0x25D785A6,0,choker},
    Look{0xCBE81428,0x20C3C88C,0x118FDC27,0,choker},
    Look{0xA4894315,0x6028AE50,0xD4216AAC,0,choker},
    Look{0x712C4115,0x624A3D54,0xFC0A410F,0,choker}
};

constexpr std::span<const Look> collection(Venue id) {
    switch (id) {
    case Venue::Nine: return nineLooks;
    case Venue::Delights: return delightsLooks;
    case Venue::Hearts: return looks;
    default: return {};
    }
}
constexpr bool stageItem(u32 item) {
    if (item==0x4A3A9B7B || item==0x035822C8) return true;
    for (const auto& venue:venues)
        for (const auto& look:collection(venue.id)) if (look.contains(item)) return true;
    return false;
}

class Rotation {
public:
    explicit Rotation(u32 seed) : rng_(seed) {}
    void reset(u32 previous) { last_=previous; orders_={}; }
    void worn(const Look& look) { last_=look.top; }
    const Look& draw(Venue venue=Venue::Hearts) {
        const auto options=collection(venue);
        if (options.empty()) return classic;
        auto& bag=orders_[venueIndex(venue)];
        // A visit elsewhere must not reset this club's remaining choices.
        // Record only the last successful garment in the story save.
        if (bag.empty() || (bag.size()==1 && options[bag.front()].top==last_)) {
            bag.resize(options.size());
            for (size_t i=0;i<options.size();++i) bag[i]=i;
            std::shuffle(bag.begin(),bag.end(),rng_);
        }
        if (bag.size()>1 && options[bag.back()].top==last_)
            std::swap(bag.front(),bag.back());
        const auto index=bag.back();
        bag.pop_back();
        return options[index];
    }
private:
    std::mt19937 rng_;
    std::array<std::vector<size_t>,venues.size()> orders_;
    u32 last_{};
};

inline bool wearing(std::span<const Piece> pieces, u32 item) {
    return item && std::any_of(pieces.begin(),pieces.end(),[item](auto& p) { return p.item()==item; });
}
inline bool basePresent(std::span<const Piece> worn, const Look& look) {
    return wearing(worn,look.top) && wearing(worn,look.bottom) && wearing(worn,look.shoes);
}
inline bool matches(std::span<const Piece> worn, const Look& look, bool layered) {
    return basePresent(worn,look) && (!look.overlay || wearing(worn,look.overlay)==layered);
}
inline const Look* identify(std::span<const Piece> worn) {
    for (const auto& venue:venues)
        for (const auto& look:collection(venue.id)) if (basePresent(worn,look)) return &look;
    return nullptr;
}
inline bool inCostume(std::span<const Piece> worn,bool requireLayer=true) {
    const auto* look=identify(worn);
    return look && (!requireLayer || !look->overlay || wearing(worn,look->overlay));
}
inline bool originalPresent(std::span<const Piece> worn, std::span<const Piece> street) {
    // Some variants of the same item have different key/LOD fields.
    for (auto& p: street) {
        if (std::none_of(worn.begin(),worn.end(),[&](const Piece& q) {
            return q.key == p.key && q.category == p.category;
        })) return false;
    }
    for (const auto& p:worn) if (stageItem(p.item()) && !wearing(street,p.item())) return false;
    return true;
}
}
