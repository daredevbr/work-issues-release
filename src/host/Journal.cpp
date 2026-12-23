#include "host/Journal.hpp"
#include <algorithm>

namespace wi::host {
void Journal::reset(u64 generation) {
    attendance_.stop();
    for (const auto& site:club::layouts)
        access(site.id,site.entranceDoors.empty()?Access::Open:Access::Unknown);
    generation_=generation;
    dirty_=false;
    retry_=0;
    introRetry_=0;
    intro_=svc_.introduction(generation_);
    optionRetry_=0;
    options_=svc_.options(generation_);
    if (!options_) log("Work preferences unavailable. Retrying without overwriting.");
    data_=svc_.career(generation_);
    if (!data_) log("QoS record unavailable. Retrying without overwriting.");
}
void Journal::sync(u32 dt) {
    if (!intro_) {
        introRetry_-=std::min(introRetry_,dt);
        if (!introRetry_) {
            intro_=svc_.introduction(generation_);
            if (!intro_) introRetry_=2000;
        }
    }
    if (!options_) {
        optionRetry_-=std::min(optionRetry_,dt);
        if (!optionRetry_) {
            options_=svc_.options(generation_);
            if (!options_) optionRetry_=2000;
        }
    }
    if (data_ && !dirty_) return;
    retry_-=std::min(retry_,dt);
    if (retry_) return;
    if (!data_) {
        data_=svc_.career(generation_);
        if (!data_) retry_=2000;
        return;
    }
    if (svc_.storeCareer(generation_,*data_)) dirty_=false;
    else retry_=2000;
}
bool Journal::recordIntroduction(Introduction value) {
    if (svc_.storeIntroduction(generation_,value)) intro_=value;
    else intro_=svc_.introduction(generation_);
    return intro_==value;
}
bool Journal::prepareInvitation() {
    // Record waiting *before* advancing the stage. Reloading a new, unread
    // invitation must never look like a completed pre-0.5 save.
    if (!intro_) return false;
    return *intro_!=Introduction::Legacy || recordIntroduction(Introduction::Waiting);
}
bool Journal::acknowledgeInvitation(bool invited) {
    if (!intro_) return false;
    if (*intro_==Introduction::Opened || (invited && *intro_==Introduction::Legacy)) return true;
    return recordIntroduction(Introduction::Opened);
}
bool Journal::toggle(Preference option) {
    if (!options_) return false;
    // Never retry an unconfirmed toggle by toggling again. If the write
    // succeeded but the readback failed, fetch the actual value next tick.
    auto desired=*options_;
    desired.toggle(option);
    if (!svc_.storeOptions(generation_,desired)) {
        options_=svc_.options(generation_);
        optionRetry_=0;
        return false;
    }
    options_=desired;
    return true;
}
void Journal::changed() {
    dirty_=true;
    sync(0);
}
void Journal::start(Venue id) {
    if (data_ && attendance_.start(*data_,id)) changed();
}
void Journal::complete(Activity service,Person guest) {
    if (data_ && attendance_.complete(*data_,service,guest)) changed();
}
void Journal::deposit(u32 dollars,u32 gratuity) {
    if (data_ && attendance_.deposit(*data_,dollars,gratuity)) changed();
}
void Journal::stop() {
    attendance_.stop();
    if (dirty_) { retry_=0; sync(0); }
}
void Journal::markRead() {
    if (data_ && !data_->read) {
        data_->read=true;
        changed();
    }
}
}
