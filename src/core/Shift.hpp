#pragma once

#include "Types.hpp"
#include <optional>
#include <random>
#include <span>
#include <vector>

namespace wi {
enum class Stop { Normal, Canceled, Occupied, Invalid, Load };
enum class Check { Ok, OutsideGrace, End, ChangedSave };

struct Session {
    u64 token{};
    Activity kind{};
    Person guest{};
    u32 activeMs{}, tipElapsed{};
    bool started{}, climax{};
    u32 quote{};
};

// Only the core can issue a credit. The host must consume it once in the
// same tick, even if a wallet read fails. Never replay it after loading.
struct Credit {
    u64 serial{}, token{};
    Activity reason{};
    u32 dollars{};
    u32 gratuity{}; // Included in dollars. One deposit even on the fee tick.
    bool mission{};
    bool operator==(const Credit&) const = default;
    explicit operator bool() const { return dollars != 0; }
};

struct Settlement {
    bool completed{};
    Credit credit{};
};

class Shift {
public:
    explicit Shift(const Settings& settings, u32 seed) : cfg_(settings), random_(seed) {}
    bool open(const World& w, bool invited, bool atDesk, bool outfitVerified);
    bool openMission(const World& w, Person boss, u32 bonus);
    Check check(const World& w, u32 dt);
    void close();
    [[nodiscard]] bool onDuty() const { return bool(owner_); }
    [[nodiscard]] bool busy() const { return run_.kind != Activity::None; }
    [[nodiscard]] const Session& run() const { return run_; }
    [[nodiscard]] Person owner() const { return owner_; }
    [[nodiscard]] Venue venue() const { return venue_; }
    [[nodiscard]] Person vip() const { return vip_; }
    [[nodiscard]] Money earnings() const { return total_; }
    [[nodiscard]] bool extraAvailable(Person guest) const;
    void leaveBooth() { vip_ = {}; }
    // Scores are scoped to this shift and the complete live identity only.
    u32 affinity(Person guest);
    u32 acceptance(Person guest) { return 20u*affinity(guest); }
    bool accepts(Activity kind, Person guest);
    void declined(Person guest);
    void talked(Person guest);
    [[nodiscard]] bool stageDue() const { return stageMs_>=60000; }
    void applaud(std::span<const Person> guests);
    void setExhausted(bool value);
    void setGroupTips(bool on) {
        cfg_.groupTips=on;
        if (!on) {
            floor_={};
            if (run_.kind==Activity::Group) run_.tipElapsed=0;
        }
    }
    // One authorized step per shift. Zero is the unpaid trial dance.
    bool mission(Person boss, u32 bonus);
    // The caller validates the live ped and asks for consent before begin.
    u64 begin(Activity kind, Person guest = {}, std::optional<u32> quote = {});
    Credit observe(u64 token, u32 dt, bool playing, bool climax = false);
    // The game's own dance stays under player control. Track tips without
    // claiming a workstation, taking a guest or blocking another interaction.
    Credit observeFloor(u32 dt, bool dancing);
    [[nodiscard]] bool durationReached() const;
    Settlement finish(u64 token, Stop reason);
    // Claims move forward even on a failed write. An ambiguous delta must
    // be reported for review, never applied twice.
    bool claim(const Credit& credit);
    void account(Money confirmed) { if (confirmed > 0) total_ += confirmed; }
private:
    struct GuestScore { Person person; u32 value; };
    bool enter(const World& w);
    std::vector<GuestScore> scores_;
    GuestScore* score(Person guest);
    void improve(Person guest);
    [[nodiscard]] bool validGuest(Person guest) const;
    Credit issue(const Session& source, u32 fee, u32 gratuity=0);
    u32 advanceTip(Session& source,u32 dt);
    Settings cfg_;
    std::mt19937 random_;
    Person owner_{}, vip_{}, boss_{};
    Venue venue_{};
    u64 generation_{}, sequence_{}, issued_{}, claimed_{}, stageMs_{};
    u32 outsideMs_{}, bonus_{};
    bool exhausted_{}, missionUsed_{};
    Money total_{};
    Credit pending_{};
    Session run_{},floor_{};
};

// The fixed upper limit comes from VISE's wallet native. Require exact
// readback. Do not silently accept a partial credit at the money cap.
enum class Payment { Confirmed, Unavailable, Full, Uncertain, Duplicate, Pending };

// VISE can create the first wallet stack through a queued game transaction.
// Retain the receipt only. No path here is allowed to submit another deposit.
struct WalletReceipt {
    Credit note{};
    u32 remaining{};
    explicit operator bool() const { return bool(note); }
    Payment check(Shift& job,Money balance,u32 elapsed) {
        if (!note) return Payment::Duplicate;
        if (job.onDuty() && balance==note.dollars) {
            job.account(note.dollars);
            *this={};
            return Payment::Confirmed;
        }
        if (job.onDuty() && balance==0 && elapsed<remaining) {
            remaining-=elapsed;
            return Payment::Pending;
        }
        *this={};
        return Payment::Uncertain;
    }
};
template<class Wallet>
Payment pay(Shift& job, Credit credit, Wallet& wallet,WalletReceipt* receipt=nullptr) {
    if (!job.claim(credit)) return Payment::Duplicate;
    const Money before = wallet.read();
    if (before < 0) return Payment::Unavailable;
    if (before > 999999999LL - credit.dollars) return Payment::Full;
    const bool ok = wallet.add(credit.dollars);
    const Money after = wallet.read();
    if (ok && before==0 && after==0 && receipt && !*receipt) {
        *receipt={credit,900};
        return Payment::Pending;
    }
    if (!ok || after != before + credit.dollars) return Payment::Uncertain;
    job.account(credit.dollars);
    return Payment::Confirmed;
}
}
