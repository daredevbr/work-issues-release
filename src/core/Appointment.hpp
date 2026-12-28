#pragma once
#include "core/Career.hpp"
#include "core/Meeting.hpp"
#include "core/Save.hpp"

namespace wi::meeting {
inline bool safeFloor(float z,float slope) {
    return std::abs(z-sound.floorZ)<=.25f && slope>=.96f && slope<=1.01f;
}

// Transient only. The save owns the street outfit and the last completed
// step. Consent, a live actor and an AE ticket never survive a reload.
enum class Phase {
    Idle, ReviewChoice, Changing, Reception, Walk, Arrival, Consent, Prepare,
    Scene, Return, Rejoin, Payment, Finish, Cancel
};
struct Appointment {
    Phase phase{};
    JobTask task{};
    u32 spoken{},wait{};
    Tutorial guide{};
    ReturnTrip trip{};
    bool uniform{},praised{},advanced{};
    using Post=club::hearts::Post;
    Post post{};
    Person owner{},staff{};
    u64 generation{};
    u32 waiting{};

    bool active() const { return phase!=Phase::Idle; }
    bool dance() const { return task==JobTask::AuditionPrivate; }
    Activity kind() const { return dance()?Activity::Private:Activity::Extra; }
    bool review() const { return task==JobTask::Review6 || task==JobTask::Review11 || task==JobTask::Review16; }
    bool current(const World& w) const {
        return generation && generation==w.generation && owner && owner==w.player && w.lucia && w.readable;
    }
    bool book(const World& w,Post counter,Person clerk,JobTask pending) {
        if (active() || !w.generation || !w.player || !w.readable || !w.lucia ||
            w.venue!=Venue::Hearts || !w.openForWork() || counter==Post::None || pending==JobTask::None)
            return false;
        task=pending;
        phase=review()?Phase::ReviewChoice:Phase::Changing;
        generation=w.generation;
        owner=w.player;
        staff=clerk;
        post=counter;
        return true;
    }
    bool atCounter(Post live) const { return post!=Post::None && live==post; }
    bool atDesk() const {
        return phase==Phase::ReviewChoice || phase==Phase::Reception || phase==Phase::Changing;
    }
    bool preparing() const { return phase==Phase::Changing; }
    bool chooseMeeting() {
        if (phase!=Phase::ReviewChoice || !review() || uniform) return false;
        phase=Phase::Changing;
        return true;
    }
    bool dressed(const Save& save) {
        if (!preparing() || !save.recovering() || save.model!=owner.model || uniform) return false;
        phase=Phase::Reception;
        uniform=true;
        spoken=wait=waiting=0;
        return true;
    }
    // Only a verified, committed outfit enables the two front desk lines.
    std::string_view line() const {
        if (!uniform || phase!=Phase::Reception || spoken>=2) return {};
        if (review()) return spoken?"desk_review_2":"desk_review_1";
        return spoken?"desk_trial_2":"desk_trial_1";
    }
    bool leaveDesk() {
        if (phase!=Phase::Reception || spoken!=2 || wait || !uniform) return false;
        phase=Phase::Walk;
        spoken=wait=waiting=0;
        return true;
    }
    bool arrive(bool present) {
        if (!present || !uniform || phase!=Phase::Walk) return false;
        phase=Phase::Arrival;
        return true;
    }
    bool pause(u32 dt,u32 limit) {
        if (waiting>=limit || dt>=limit-waiting) return false;
        waiting+=dt;
        return true;
    }
    bool ownsWardrobe(const Save& save,Person player,bool changing) const {
        if (phase==Phase::Changing)
            return changing && (!save.recovering() || save.model==player.model);
        if (changing || (phase==Phase::Reception && !uniform)) return false;
        return uniform ? save.recovering() && save.model==player.model : !save.recovering();
    }
    bool compliment(bool playing) {
        if (phase!=Phase::Scene || !dance() || !uniform || !playing || praised) return false;
        praised=true;
        return true;
    }
    bool returning() const { return phase==Phase::Return || phase==Phase::Rejoin; }
    // Rejoin requires a terminal receipt. Only a fresh, fully observed pair
    // and uniform can commit the first step or continue to the offer.
    bool canRecord(ReturnFrame frame,bool phoneFree,bool present,bool dressed) const {
        return phase==Phase::Rejoin && dance() && uniform && trip.placeId &&
               frame.together() && phoneFree && present && dressed;
    }
    void nextStep() {
        phase=Phase::Arrival;
        task=JobTask::AuditionExtra;
        guide={};
        trip={};
        spoken=wait=waiting=0;
        praised=advanced=false;
    }
    // An interrupted save does not establish who put Lucia in the booth.
    // Only offer an explicit way out. Never advance, dress or pay on recovery.
    static bool recovery(JobTask pending,bool idle,bool clear) {
        return pending==JobTask::AuditionPrivate && idle && clear;
    }
};
}
