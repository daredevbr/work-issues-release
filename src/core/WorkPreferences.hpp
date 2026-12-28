#pragma once

#include "Types.hpp"
#include <optional>
#include <string>

namespace wi {
// Permanent bits in WIP1. Store opt-outs, so an existing player starts with
// every new capability enabled. Onlygram is the recovery path, never a bit.
enum class Preference : u32 { QoSShortcut=1, PrivateDances=2, Extras=4 };
inline constexpr std::array preferences{
    Preference::QoSShortcut, Preference::PrivateDances, Preference::Extras
};

class WorkPreferences {
public:
    bool enabled(Preference choice) const {
        return !(disabled_ & static_cast<u32>(choice));
    }
    void toggle(Preference choice) { disabled_^=static_cast<u32>(choice); }
    bool offers(Activity kind) const {
        if (kind==Activity::Private) return enabled(Preference::PrivateDances);
        if (kind==Activity::Extra) return enabled(Preference::Extras);
        return true;
    }
    bool menOnly(const Settings& config) const { return guests_.value_or(config.menOnly); }
    bool groupTips(const Settings& config) const { return tips_.value_or(config.groupTips); }
    Settings::Fees base(const Settings& config,Venue id) const;
    void setGuests(bool menOnly) { guests_=menOnly; }
    void setGroupTips(bool enabled) { tips_=enabled; }
    bool setFees(Venue id,Settings::Fees fees);
    std::string encode() const;
    std::string encodeV2() const;
    static std::optional<WorkPreferences> decode(std::string_view bytes);
    bool operator==(const WorkPreferences&) const = default;
private:
    u32 disabled_{};
    std::optional<bool> guests_,tips_;
    // {0,0} inherits the INI for the venue. Index is the persistent ID minus one.
    std::array<std::array<u32,2>,3> fees_{};
};
}
