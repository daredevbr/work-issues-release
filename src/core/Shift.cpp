#include "Shift.hpp"
#include "Timing.hpp"
#include "Career.hpp"
#include "Meeting.hpp"

#include <algorithm>
#include <limits>

namespace wi {
bool Shift::open(const World& w, bool invited, bool atDesk, bool outfitVerified) {
    return invited && atDesk && outfitVerified && enter(w);
}

bool Shift::openMission(const World& w, Person boss, u32 bonus) {
    if (!w.generation || w.venue!=Venue::Hearts || !enter(w)) return false;
    if (mission(boss,bonus)) return true;
    close();
    return false;
}

bool Shift::enter(const World& w) {
    const auto index=venueIndex(w.venue);
    if (index>=venues.size() || !venues[index].active ||
        onDuty() || !w.openForWork() ||
        !w.eligible(cfg_) || (cfg_.blockWithJason && w.jasonInside)) return false;
    generation_ = w.generation;
    venue_ = w.venue;
    owner_ = w.player;
    total_ = 0;
    outsideMs_ = 0;
    return true;
}

Check Shift::check(const World& w, u32 dt) {
    if (w.generation != generation_) return Check::ChangedSave;
    if (!onDuty() || w.player != owner_ || !w.eligible(cfg_) || !w.story.allows(venue_)) return Check::End;
    if (w.inside) {
        // A brief unloaded doorway can recover. Arrival in a different
        // club always ends the old shift, even inside the exit grace time.
        if (w.venue != venue_ || !w.accepting) return Check::End;
        outsideMs_ = 0;
        return Check::Ok;
    }
    // Keep the original cap on the first observation. After it the
    // response budget uses the technical clock, not billable slices.
    outsideMs_=technical::advance(outsideMs_,outsideMs_ ? dt : std::min(dt,500u),cfg_.exitGraceMs);
    floor_ = {};
    return outsideMs_ >= cfg_.exitGraceMs ? Check::End : Check::OutsideGrace;
}

void Shift::close() {
    owner_ = {};
    venue_ = Venue::None;
    vip_ = {};
    run_ = {};
    floor_ = {};
    claimed_ = issued_;
    pending_ = {};
    outsideMs_ = 0;
    generation_ = 0;
    scores_.clear();
    stageMs_ = 0;
    exhausted_ = false;
    boss_ = {};
    bonus_ = 0;
    missionUsed_ = false;
}

bool Shift::validGuest(Person guest) const {
    return onDuty() && guest && (guest.a!=owner_.a || guest.b!=owner_.b) &&
           (boss_ ? guest==boss_ : guest.model!=meeting::model);
}

bool Shift::extraAvailable(Person guest) const {
    if (busy() || outsideMs_ || !validGuest(guest)) return false;
    if (boss_) return !missionUsed_ && bonus_ && guest==boss_;
    return !exhausted_ && (vip_ ? guest == vip_ : cfg_.directExtras);
}

Shift::GuestScore* Shift::score(Person guest) {
    if (!validGuest(guest) || boss_) return nullptr;
    for (auto& entry:scores_) if (entry.person==guest) return &entry;
    // Assign on first contact, including the first audience award. Guests
    // streamed into the venue later never inherit an earlier crowd's points.
    scores_.push_back({guest,std::uniform_int_distribution<u32>(1,3)(random_)});
    return &scores_.back();
}

u32 Shift::affinity(Person guest) {
    const auto entry=score(guest);
    return entry ? entry->value : 0;
}

bool Shift::accepts(Activity kind, Person guest) {
    if (!validGuest(guest) || boss_ || busy() || outsideMs_ || !needsCustomer(kind) ||
        (vip_ && guest!=vip_)) return false;
    const bool service=kind==Activity::Private || kind==Activity::Extra;
    if ((service && exhausted_) || (kind==Activity::Extra && !extraAvailable(guest))) return false;
    const auto percent=service ? acceptance(guest) : cfg_.acceptPercent;
    return std::uniform_int_distribution<u32>(1,100)(random_)<=percent;
}

void Shift::declined(Person guest) {
    if (busy() || outsideMs_) return;
    if (auto entry=score(guest); entry && entry->value>1) --entry->value;
}

void Shift::improve(Person guest) {
    if (auto entry=score(guest); entry && entry->value<5) ++entry->value;
}

void Shift::talked(Person guest) {
    if (!busy() && !outsideMs_) improve(guest);
}

void Shift::applaud(std::span<const Person> guests) {
    if (!stageDue()) return;
    const auto minutes=stageMs_/60000;
    stageMs_%=60000;
    for (auto pos=guests.begin();pos!=guests.end();++pos) {
        if (std::find(guests.begin(),pos,*pos)!=pos) continue;
        if (auto entry=score(*pos))
            entry->value+=static_cast<u32>(std::min<u64>(minutes,5u-entry->value));
    }
}

void Shift::setExhausted(bool value) {
    exhausted_=value;
    if (value) {
        floor_={};
        run_.tipElapsed=0;
    }
}

bool Shift::mission(Person boss, u32 bonus) {
    if (!onDuty() || owner_.model==meeting::model || venue_!=Venue::Hearts || !boss || boss.model!=meeting::model ||
        (boss.a==owner_.a && boss.b==owner_.b) || boss_ || busy() || vip_ || outsideMs_ ||
        (bonus && bonus!=1125 && bonus!=10000)) return false;
    boss_=boss;
    bonus_=bonus;
    floor_={};
    return true;
}

u64 Shift::begin(Activity kind, Person guest, std::optional<u32> quote) {
    if (!onDuty() || busy() || outsideMs_ || kind == Activity::None) return 0;
    if (needsCustomer(kind) != bool(guest)) return 0;
    if (guest && !validGuest(guest)) return 0;
    if (kind == Activity::Pair && vip_) return 0;
    if (vip_ && guest != vip_) return 0;
    if (kind == Activity::Extra && !extraAvailable(guest)) return 0;
    u32 fee{};
    if (boss_) {
        if (missionUsed_ || guest!=boss_ || kind!=(bonus_ ? Activity::Extra : Activity::Private)) return 0;
        missionUsed_=true;
        fee=bonus_;
    } else if (kind==Activity::Private || kind==Activity::Extra) {
        if (exhausted_) return 0;
        fee=quote.value_or(kind==Activity::Private ? cfg_.privateFee : cfg_.extraFee);
        if (!fee || fee>std::numeric_limits<u32>::max()-cfg_.tipHigh) return 0;
    }
    floor_ = {};
    run_ = {++sequence_, kind, guest};
    run_.quote=fee;
    return run_.token;
}

Credit Shift::issue(const Session& source, u32 fee, u32 gratuity) {
    pending_ = {++issued_, source.token, source.kind, fee+gratuity, gratuity, bool(boss_)};
    return pending_;
}

u32 Shift::advanceTip(Session& source,u32 dt) {
    source.tipElapsed += std::min(dt,500u);
    if (source.tipElapsed < cfg_.tipMs) return 0;
    source.tipElapsed -= cfg_.tipMs;
    // Preserve old INIs. Limit the draw itself even when both endpoints
    // were above the current profession's maximum.
    const auto low=std::clamp(cfg_.tipLow,1u,50u);
    return std::uniform_int_distribution<u32>(low,std::clamp(cfg_.tipHigh,low,50u))(random_);
}

Credit Shift::observeFloor(u32 dt,bool dancing) {
    if (!dancing || !cfg_.groupTips || !onDuty() || busy() || vip_ || outsideMs_ || exhausted_ || boss_) {
        floor_ = {};
        return {};
    }
    // A run of INPUT_DANCE belongs to the same pay category as Group.
    // Allocate one receipt source for the entire uninterrupted hold.
    if (!floor_.token) floor_ = {++sequence_,Activity::Group};
    const auto tip=advanceTip(floor_,dt);
    return tip ? issue(floor_,0,tip) : Credit{};
}

Credit Shift::observe(u64 token, u32 dt, bool playing, bool climax) {
    if (!busy() || token != run_.token || !playing || outsideMs_) return {};
    run_.started = true;
    run_.climax |= climax;
    const u32 step = std::min(dt, 500u);
    const u32 before = run_.activeMs;
    run_.activeMs += std::min(step, std::numeric_limits<u32>::max() - before);
    if (run_.kind==Activity::Pole || run_.kind==Activity::Group)
        stageMs_+=run_.activeMs-before;
    if (exhausted_ || boss_) return {};
    // Tips continue after the private fee. Combine simultaneous earnings
    // before issuing a receipt, including the default third tip at 45 s.
    const bool privateDance = run_.kind == Activity::Private;
    const bool earnedFee = privateDance && before < cfg_.privateMs && run_.activeMs >= cfg_.privateMs;
    u32 tip=0;
    if (run_.kind == Activity::Pole || (cfg_.groupTips && run_.kind==Activity::Group) ||
        (cfg_.privateTips && privateDance)) {
        tip=advanceTip(run_,step);
    }
    return earnedFee || tip ? issue(run_,earnedFee ? run_.quote : 0,tip) : Credit{};
}

bool Shift::durationReached() const {
    if (!run_.started) return false;
    switch (run_.kind) {
    case Activity::Hug: return run_.activeMs >= cfg_.hugMs;
    case Activity::Kiss: return run_.activeMs >= cfg_.kissMs;
    case Activity::Private: return run_.activeMs >= cfg_.privateMs;
    case Activity::Extra: return run_.activeMs >= cfg_.minExtraMs && (!cfg_.requireClimax || run_.climax);
    case Activity::Pair: return run_.activeMs>0;
    case Activity::Pole:
    case Activity::Group: return true;
    default: return false;
    }
}

Settlement Shift::finish(u64 token, Stop reason) {
    if (!busy() || token != run_.token) return {};
    Settlement result{};
    if (reason == Stop::Normal && !outsideMs_ && durationReached()) {
        result.completed = true;
        switch (run_.kind) {
        case Activity::Private: if (!boss_) vip_ = run_.guest; break;
        case Activity::Extra: if (boss_ || !exhausted_) result.credit=issue(run_,run_.quote); break;
        case Activity::Hug:
        case Activity::Kiss:
        case Activity::Pair: improve(run_.guest); break;
        default: break;
        }
    }
    if (run_.kind != Activity::Private || !result.completed) vip_ = {};
    run_ = {};
    return result;
}

bool Shift::claim(const Credit& credit) {
    if (!onDuty() || !credit || credit!=pending_ || !credit.token || credit.token != sequence_ ||
        credit.serial != issued_ || credit.serial <= claimed_) return false;
    claimed_ = credit.serial;
    return true;
}
}
