#include "host/Journal.hpp"
#include <algorithm>

namespace wi::host {
void Journal::reset(u64 generation) {
    attendance_.stop();
    activeTask_=settling_=JobTask::None;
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
    renewing_.reset();
    notify_=exhaustedNow_=false;
    readProfession();
    if (!data_) log("QoS record unavailable. Retrying without overwriting.");
}
void Journal::readProfession() {
    bool legacy{};
    data_=svc_.profession(generation_,legacy);
    if (!data_) return;
    if (!data_->exhausted()) exhaustedNow_=false;
    if (legacy) {
        // A checked WIJ2 record has no service time. Promote it even when
        // partial or empty. Do not expose new capacity before readback.
        renew();
        return;
    }
    if (renewing_) {
        notify_=*data_==*renewing_;
        renewing_.reset();
    }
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
        readProfession();
        if (!data_) retry_=2000;
        return;
    }
    if (svc_.storeProfession(generation_,*data_)) dirty_=false;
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
    if (!options_ || std::find(preferences.begin(),preferences.end(),option)==preferences.end())
        return false;
    auto desired=*options_;
    desired.toggle(option);
    return recordOptions(desired);
}
bool Journal::setGuests(bool menOnly) {
    if (!options_) return false;
    auto desired=*options_;
    desired.setGuests(menOnly);
    return recordOptions(desired);
}
bool Journal::setGroupTips(bool enabled) {
    if (!options_) return false;
    auto desired=*options_;
    desired.setGroupTips(enabled);
    return recordOptions(desired);
}
bool Journal::setFees(Venue id,Settings::Fees fees) {
    if (!options_) return false;
    auto desired=*options_;
    return desired.setFees(id,fees) && recordOptions(desired);
}
bool Journal::recordOptions(const WorkPreferences& desired) {
    // Never retry an unconfirmed toggle by toggling again. If the write
    // succeeded but the readback failed, fetch the actual value next tick.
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
bool Journal::commit(const Profession& next) {
    if (!data_ || dirty_) return false;
    if (!svc_.storeProfession(generation_,next)) {
        // An ambiguous write cannot authorize a deposit, or be replayed
        // as a fresh mission. Reload the actual key on the next sync.
        data_.reset();
        retry_=0;
        return false;
    }
    data_=next;
    return true;
}
void Journal::start(Venue id) {
    if (data_ && attendance_.start(*data_,id)) changed();
}
void Journal::complete(Activity service,Person guest,u64 token,u64 now) {
    // Only the first live crossing. A saved exhausted profession, a booth
    // re-entry or a second read of the same receipt cannot arm the notice.
    const bool available=data_ && !data_->exhausted();
    if (data_ && attendance_.complete(*data_,service,guest,token,now)) {
        notify_=false;
        if (available && data_->exhausted()) exhaustedNow_=true;
        changed();
    }
}
void Journal::deposit(u32 dollars,u32 gratuity) {
    if (data_ && attendance_.deposit(data_->history,dollars,gratuity)) changed();
}
void Journal::stop() {
    attendance_.stop();
    if (dirty_) { retry_=0; sync(0); }
}
void Journal::markRead() {
    if (data_ && !data_->history.read) {
        data_->history.read=true;
        changed();
    }
}
void Journal::markTaskRead(u32 count) {
    if (data_ && data_->markTaskRead(count)) changed();
}
void Journal::markTaskNotified() {
    if (data_ && data_->markTaskNotified()) changed();
}
bool Journal::requestAudition(Venue venue) {
    if (!data_ || working()) return false;
    auto next=*data_;
    return next.requestAudition(venue) && commit(next);
}
bool Journal::beginTask(JobTask task) {
    if (!data_ || dirty_ || working() || activeTask_!=JobTask::None ||
        settling_!=JobTask::None || task==JobTask::None || data_->pendingTask()!=task) return false;
    activeTask_=task;
    return true;
}
void Journal::interruptTask() {
    activeTask_=JobTask::None;
}
bool Journal::finishTask(JobTask task) {
    if (!data_ || task==JobTask::None || activeTask_!=task) return false;
    activeTask_=JobTask::None;
    auto next=*data_;
    if (!next.finishTask(task) || !commit(next)) return false;
    // The durable snapshot consumes the task before the single wallet
    // attempt. Only this live generation can clear the uncertainty bit.
    if (task!=JobTask::AuditionPrivate) settling_=task;
    return true;
}
bool Journal::settleTask(JobTask task,bool confirmed) {
    if (!data_ || task==JobTask::None || settling_!=task) return false;
    settling_=JobTask::None;
    if (!confirmed) return true;
    if (!data_->confirmPayment(task)) return false;
    changed();
    return !dirty_;
}
void Journal::renew() {
    auto next=*data_;
    const bool announce=next.exhausted();
    next.clearQuota();
    if (announce) renewing_=next;
    if (commit(next)) {
        notify_=announce;
        exhaustedNow_=false;
        renewing_.reset();
    } else retry_=1000;
}
void Journal::checkQuota(u64 now,bool offDuty) {
    if (!data_ || !data_->workedToday() || !now) return;
    if (data_->needsClock) {
        data_->lastWork=std::max(now,data_->lastWork);
        data_->needsClock=false;
        changed();
        return;
    }
    if (!offDuty || working() || activeTask_!=JobTask::None ||
        settling_!=JobTask::None || dirty_ || !data_->due(now)) return;
    renew();
}
bool Journal::resetProfession() {
    if (!data_ || working() || activeTask_!=JobTask::None || settling_!=JobTask::None) return false;
    if (!commit(data_->fresh())) return false;
    notify_=exhaustedNow_=false;
    return true;
}
}
