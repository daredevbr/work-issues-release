#include "WorkPreferences.hpp"
#include "Wire.hpp"

namespace wi {
namespace {
constexpr u32 knownMask=static_cast<u32>(Preference::QoSShortcut) |
                        static_cast<u32>(Preference::PrivateDances) |
                        static_cast<u32>(Preference::Extras);
bool venue(Venue id) { return id>=Venue::Hearts && id<=Venue::Delights; }

// Preserve the original opt-out word. Two tri-state words distinguish
// inherited values (0) from explicit off (1) and on (2) for this save.
u32 choice(std::optional<bool> value) { return value ? (*value?2u:1u) : 0u; }
void put(std::string& bytes,u32 value) {
    wire::append(bytes,value);
    wire::append(bytes,~value);
}
}

Settings::Fees WorkPreferences::base(const Settings& config,Venue id) const {
    if (!venue(id)) return {};
    const auto i=static_cast<u32>(id)-1;
    const auto& stored=fees_[i];
    if (stored[0]) return {stored[0],stored[1]};
    const auto& defaults=config.clubFees[i];
    return {defaults.dance?defaults.dance:config.privateFee,
            defaults.extra?defaults.extra:config.extraFee};
}
bool WorkPreferences::setFees(Venue id,Settings::Fees amounts) {
    if (!venue(id) || !amounts.dance || amounts.dance>999999 ||
        !amounts.extra || amounts.extra>999999) return false;
    fees_[static_cast<u32>(id)-1]={amounts.dance,amounts.extra};
    return true;
}
std::string WorkPreferences::encode() const {
    if (guests_ || tips_ || fees_!=decltype(fees_){}) return encodeV2();
    std::string bytes="WIP1";
    put(bytes,disabled_);
    return bytes;
}
std::string WorkPreferences::encodeV2() const {
    std::string bytes="WIP2";
    put(bytes,disabled_);
    put(bytes,choice(guests_));
    put(bytes,choice(tips_));
    for (u32 i=0;i<fees_.size();++i) {
        put(bytes,i+1);
        put(bytes,fees_[i][0]);
        put(bytes,fees_[i][1]);
    }
    return bytes;
}

std::optional<WorkPreferences> WorkPreferences::decode(std::string_view bytes) {
    const bool legacy=bytes.starts_with("WIP1");
    WorkPreferences options;
    std::array<u32,3+3*std::tuple_size_v<decltype(fees_)>> words{};
    if (!legacy && !bytes.starts_with("WIP2")) return {};
    const size_t count=legacy?1:words.size();
    if (bytes.size()!=4+count*2*sizeof(u32)) return {};
    bytes.remove_prefix(4);
    for (size_t i=0;i<count;++i) {
        words[i]=wire::read<u32>(bytes);
        if (wire::read<u32>(bytes)!=~words[i]) return {};
    }
    if (words[0]&~knownMask) return {};
    options.disabled_=words[0];
    if (legacy) return options;
    if (words[1]>2 || words[2]>2) return {};
    if (words[1]) options.guests_=words[1]==2;
    if (words[2]) options.tips_=words[2]==2;
    for (size_t i=3;i<count;i+=3) {
        if (words[i]!=i/3) return {};
        if (!words[i+1] && !words[i+2]) continue;
        if (!options.setFees(static_cast<Venue>(words[i]),{words[i+1],words[i+2]})) return {};
    }
    return options;
}
}
