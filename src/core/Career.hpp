#pragma once

#include "Types.hpp"
#include <optional>
#include <string>
#include <vector>

namespace wi {
// Numeric values are part of the save format. Do not infer a venue from
// screen order, a translated string or a world coordinate.
struct VenueInfo {
    Venue id;
    std::string_view name;
    bool active;
};
inline constexpr std::array venues{
    VenueInfo{Venue::Hearts,"Jack of Hearts",true},
    VenueInfo{Venue::Nine,"Nine1Nine",true},
    VenueInfo{Venue::Delights,"Delights",true}
};
constexpr size_t venueIndex(Venue id) {
    for (size_t i=0;i<venues.size();++i) if (venues[i].id==id) return i;
    return venues.size();
}

struct Totals {
    u32 shifts{},clients{},privateDances{},extras{};
    u64 earned{},tips{};
    u64 services() const { return u64(privateDances)+extras; }
    bool operator==(const Totals&) const = default;
};
struct Career {
    // WI02.messages remains the single source for delivery and installation.
    // A read receipt is private to this save and never sent to the game.
    bool read{};
    std::array<Totals,venues.size()> clubs{};
    bool operator==(const Career&) const = default;
};

std::string encodeCareer(const Career& career);
std::optional<Career> decodeCareer(std::string_view bytes);

// A guest identity is meaningful only in the current shift. It never goes
// into the save. Counters live independently of the financial transaction.
class Attendance {
public:
    bool start(Career& career,Venue id);
    void stop();
    bool complete(Career& career,Activity service,Person guest);
    bool deposit(Career& career,u32 dollars,u32 gratuity);
    bool working() const { return current_<venues.size(); }
    bool workingAt(Venue id) const { return working() && venues[current_].id==id; }
    u64 earnings() const { return shiftMoney_; }
private:
    size_t current_=venues.size();
    std::vector<Person> guests_;
    u64 shiftMoney_{};
};
}
