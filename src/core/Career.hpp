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

enum class JobTask : u32 { None, AuditionPrivate, AuditionExtra, Review6, Review11, Review16 };
enum class Audition : u32 { NotRequested, Private, Extra, Passed };
enum class Reception { Directions, Request, Dance, Extra, Review, Shift };

// One allowance for all clubs. WIJ3 counts story minutes, not calendar days.
struct Profession {
    Career history{};
    u32 xp{},privateToday{},extrasToday{};
    Audition audition{};
    u32 reviewed{},readCount{},notifiedCount{},unconfirmed{};
    static constexpr u64 breakMinutes=8*60;
    u64 lastWork{};
    bool needsClock{};

    bool operator==(const Profession&) const = default;
    u32 level() const { return 1+xp/4; }
    u32 progressPercent() const { return xp==76?100:(xp%4)*25; }
    bool exhausted() const { return privateToday>=4 || extrasToday>=2; }
    bool workedToday() const { return privateToday || extrasToday; }
    bool qualified() const { return audition==Audition::Passed; }
    u32 pendingReviews() const { return xp/20-reviewed; }
    JobTask pendingTask() const;
    Reception reception(Venue venue) const;
    bool requestAudition(Venue venue);
    bool finishTask(JobTask task);
    bool confirmPayment(JobTask task);
    bool paymentUncertain() const { return unconfirmed!=0; }
    u32 taskMessages() const { return (audition==Audition::NotRequested?0u:1u)+xp/20; }
    // Count groups, not screen pages. A group has a call and, only
    // after a confirmed payment, a separate private reply from Boobie.
    bool hasReply(u32 group) const {
        return qualified() && group<=reviewed && group<4 && !(unconfirmed & (1u<<group));
    }
    u32 taskReads() const { return readCount; }
    bool taskUnread() const { return readCount<taskMessages(); }
    bool taskNotice() const { return notifiedCount<taskMessages(); }
    bool markTaskRead(u32 count);
    bool markTaskNotified();
    u64 availableAt() const { return lastWork && !needsClock ? lastWork+breakMinutes : 0; }
    bool due(u64 now) const { return availableAt() && now>=availableAt(); }
    void clearQuota();
    Profession fresh() const { return {}; }
};

std::string encodeProfession(const Profession& state);
std::optional<Profession> decodeProfession(std::string_view bytes);

// A guest identity is meaningful only in the current shift. It never goes
// into the save. Counters live independently of the financial transaction.
class Attendance {
public:
    bool start(Career& career,Venue id);
    bool start(Profession& state,Venue id);
    void stop();
    bool complete(Career& career,Activity service,Person guest);
    bool complete(Profession& state,Activity service,Person guest,u64 token,u64 now);
    bool deposit(Career& career,u32 dollars,u32 gratuity);
    bool working() const { return current_<venues.size(); }
    bool workingAt(Venue id) const { return working() && venues[current_].id==id; }
    u64 earnings() const { return shiftMoney_; }
private:
    size_t current_=venues.size();
    std::vector<Person> guests_;
    u64 shiftMoney_{};
    u64 lastService_{};
};
}
