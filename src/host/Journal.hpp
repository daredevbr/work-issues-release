#pragma once

#include "host/Platform.hpp"

namespace wi::host {
// Only the currently loaded story generation can consume these records.
// A failed save retries the absolute snapshot, never the game payment.
class Journal {
public:
    explicit Journal(Services& svc) : svc_(svc) {}
    void reset(u64 generation);
    void sync(u32 dt);
    void start(Venue id);
    void complete(Activity service,Person guest);
    void deposit(u32 dollars,u32 gratuity);
    void stop();
    void markRead();
    bool prepareInvitation();
    bool acknowledgeInvitation(bool invited);
    bool qos(bool invited) const { return qosAvailable(invited,intro_); }
    bool toggle(Preference option);
    // Session-only availability for the QoS directory and both presenters.
    Access access(Venue id) const {
        const auto index=venueIndex(id);
        return index<access_.size()?access_[index]:Access::Unknown;
    }
    void access(Venue id,Access state) {
        if (const auto i=venueIndex(id); i<access_.size()) access_[i]=state;
    }
    const auto& openings() const { return access_; }
    const auto& options() const { return options_; }
    bool offers(Activity kind) const {
        // If the record is temporarily unreadable keep the ordinary club
        // activities, but never guess that a paid offer was enabled.
        return options_ ? options_->offers(kind) :
            kind!=Activity::Private && kind!=Activity::Extra;
    }
    const Career* data() const { return data_ ? &*data_ : nullptr; }
    bool pending() const { return dirty_; }
    bool working() const { return attendance_.working(); }
    bool workingAt(Venue id) const { return attendance_.workingAt(id); }
    u64 earnings() const { return attendance_.earnings(); }
private:
    Services& svc_;
    std::array<Access,venues.size()> access_{};
    std::optional<Career> data_;
    std::optional<WorkPreferences> options_;
    std::optional<Introduction> intro_;
    u32 introRetry_{};
    bool recordIntroduction(Introduction value);
    u32 optionRetry_{};
    Attendance attendance_;
    u64 generation_{};
    u32 retry_{};
    bool dirty_{};
    void changed();
};
}
