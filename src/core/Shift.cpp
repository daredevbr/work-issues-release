#include "Shift.hpp"
#include "Career.hpp"

#include <algorithm>
#include <limits>

namespace wi {
bool Shift::open(const World& w, bool invited, bool atDesk, bool outfitVerified) {
    const auto index=venueIndex(w.venue);
    if (index>=venues.size() || !venues[index].active ||
        onDuty() || !invited || !atDesk || !outfitVerified || !w.openForWork() ||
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
    outsideMs_ += std::min(dt, 500u);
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
}

bool Shift::extraAvailable(Person guest) const {
    return onDuty() && !busy() && guest && guest != owner_ &&
           (vip_ ? guest == vip_ : cfg_.directExtras);
}

bool Shift::accepts() {
    return std::uniform_int_distribution<u32>(1, 100)(random_) <= cfg_.acceptPercent;
}

u64 Shift::begin(Activity kind, Person guest) {
    if (!onDuty() || busy() || outsideMs_ || kind == Activity::None || guest == owner_) return 0;
    if (needsCustomer(kind) != bool(guest)) return 0;
    if (vip_ && guest != vip_) return 0;
    if (kind == Activity::Extra && !extraAvailable(guest)) return 0;
    floor_ = {};
    run_ = {++sequence_, kind, guest};
    return run_.token;
}

Credit Shift::issue(const Session& source, u32 fee, u32 gratuity) {
    pending_ = {++issued_, source.token, source.kind, fee+gratuity, gratuity};
    return pending_;
}

u32 Shift::advanceTip(Session& source,u32 dt) {
    source.tipElapsed += std::min(dt,500u);
    if (source.tipElapsed < cfg_.tipMs) return 0;
    source.tipElapsed -= cfg_.tipMs;
    return std::uniform_int_distribution<u32>(cfg_.tipLow, cfg_.tipHigh)(random_);
}

Credit Shift::observeFloor(u32 dt,bool dancing) {
    if (!dancing || !cfg_.groupTips || !onDuty() || busy() || vip_ || outsideMs_) {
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
    // Tips continue after the private fee. Combine simultaneous earnings
    // before issuing a receipt, including the default third tip at 45 s.
    const bool privateDance = run_.kind == Activity::Private;
    const bool earnedFee = privateDance && before < cfg_.privateMs && run_.activeMs >= cfg_.privateMs;
    u32 tip=0;
    if (run_.kind == Activity::Pole || (cfg_.groupTips && run_.kind == Activity::Group) ||
        (cfg_.privateTips && privateDance)) {
        tip=advanceTip(run_,step);
    }
    return earnedFee || tip ? issue(run_,earnedFee ? cfg_.privateFee : 0,tip) : Credit{};
}

bool Shift::durationReached() const {
    if (!run_.started) return false;
    switch (run_.kind) {
    case Activity::Hug: return run_.activeMs >= cfg_.hugMs;
    case Activity::Kiss: return run_.activeMs >= cfg_.kissMs;
    case Activity::Private: return run_.activeMs >= cfg_.privateMs;
    case Activity::Extra: return run_.activeMs >= cfg_.minExtraMs && (!cfg_.requireClimax || run_.climax);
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
        case Activity::Private: vip_ = run_.guest; break;
        case Activity::Extra: result.credit = issue(run_,cfg_.extraFee); break;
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
