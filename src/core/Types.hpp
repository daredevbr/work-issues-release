#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace wi {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using Money = std::int64_t;

// An entity is a two-cell reference, not a GTA V integer. The extra model
// check catches a stale or recycled reference before moving or paying anyone.
struct Person {
    u64 a{}, b{}, model{};
    constexpr explicit operator bool() const { return (a || b) && model != 0; }
    bool operator==(const Person&) const = default;
};

enum class Activity : u32 { None, Hug, Kiss, Pole, Group, Private, Extra, Pair };
// Persisted IDs in WIJ1. None is used only outside a verified venue.
enum class Venue : u32 { None=0, Hearts=1, Nine=2, Delights=3 };
enum class Access { Unknown, Open, Closed, StoryLocked };
enum class Gate { Welcome, Dealer, Boobie };
enum class Language { Auto, English, Portuguese };

struct Settings {
    Language language{Language::Auto};
    Gate gate{Gate::Boobie};
    bool menOnly{true}, directExtras{true}, groupTips{true}, privateTips{true}, diagnostics{};
    bool phoneTile{true}, requireClimax{}, blockWithJason{};
    u32 tipLow{1}, tipHigh{50}, tipMs{15000}, privateFee{500}, extraFee{1000};
    struct Fees { u32 dance{},extra{}; bool operator==(const Fees&) const = default; };
    std::array<Fees,3> clubFees{};
    // Zero means inherit the original global fee. Round to the nearest dollar.
    u32 price(Venue id,Activity kind,u32 level) const {
        if (id<Venue::Hearts || id>Venue::Delights || level<1 || level>20 ||
            (kind!=Activity::Private && kind!=Activity::Extra)) return 0;
        const auto& fees=clubFees[static_cast<u32>(id)-1];
        const auto base=kind==Activity::Private ? (fees.dance?fees.dance:privateFee) :
                                                  (fees.extra?fees.extra:extraFee);
        const auto percent=level<=5?75u:level<=10?100u:level<=15?150u:200u;
        return (base*percent+50)/100;
    }
    u32 privateMs{45000}, minExtraMs{}, hugMs{5000}, kissMs{6000};
    u32 offerPauseMs{8000}, exitGraceMs{2000}, acceptPercent{85};
};

struct Story {
    bool chapter3Reached{}, welcome{}, dealer{}, boobie{}, firstImpressions{};

    [[nodiscard]] constexpr bool unlocked(Gate gate) const {
        if (!chapter3Reached || !welcome) return false;
        switch (gate) {
        case Gate::Welcome: return true;
        case Gate::Dealer: return dealer;
        case Gate::Boobie: return boobie;
        }
        return false;
    }

    // A custom early invitation never opens Delights ahead of the campaign.
    // This check also applies when loading a save with an existing career.
    [[nodiscard]] constexpr bool allows(Venue site) const {
        return site!=Venue::Delights || (unlocked(Gate::Boobie) && firstImpressions);
    }
};

struct World {
    u64 generation{};
    Person player{};
    bool readable{}, lucia{}, freeRoam{}, danger{}, inside{}, jasonInside{};
    Story story{};
    Venue venue{};
    bool accepting{true}; // Session-only availability from the venue directory.
    bool loading{}; // Explicit loading screen, distinct from a missing actor or a player switch.
    [[nodiscard]] bool openForWork() const {
        return inside && accepting && story.allows(venue);
    }
    [[nodiscard]] bool eligible(const Settings& s) const {
        return readable && player && lucia && freeRoam && !danger && story.unlocked(s.gate);
    }
};

constexpr bool isSocial(Activity kind) {
    return kind == Activity::Hug || kind == Activity::Kiss;
}
constexpr bool needsCustomer(Activity kind) {
    return isSocial(kind) || kind == Activity::Private || kind == Activity::Extra || kind == Activity::Pair;
}

constexpr std::string_view name(Activity kind) {
    switch (kind) {
    case Activity::Hug: return "hug";
    case Activity::Kiss: return "kiss";
    case Activity::Pole: return "pole";
    case Activity::Group: return "group";
    case Activity::Private: return "private";
    case Activity::Extra: return "extra";
    case Activity::Pair: return "pair";
    default: return "idle";
    }
}

// Wrap-safe 32-bit game time. A paused game, save load or GPU hitch cannot
// manufacture a string of tips or make a newly started scene count as complete.
class PlayClock {
    u32 last_{};
    bool primed_{};
public:
    u32 sample(u32 raw, bool paused) {
        const u32 elapsed = raw - last_;
        last_ = raw;
        const bool count = primed_ && !paused && elapsed <= 500;
        primed_ = !paused;
        return count ? elapsed : 0;
    }
};
}
