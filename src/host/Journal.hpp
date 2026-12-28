#pragma once

#include "host/Platform.hpp"

namespace wi::host {
// Only the currently loaded story generation can consume these records.
// A failed save retries the absolute snapshot, never the game payment.
class WorkStatus {
public:
    WorkStatus()=default;
    WorkStatus(Profession progress,WorkPreferences prefs)
        : data_(std::move(progress)),options_(std::move(prefs)) {}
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
    struct ThreadPage {
        u32 group{};
        bool reply{};
        u32 receipt{};
    };
    // The four calls stay in level order even if several reviews queue up.
    // Reading the call must not acknowledge an unseen reply on the next page.
    std::optional<ThreadPage> taskPage(u32 page) const {
        if (!data_ || page<3) return {};
        u32 index=3;
        for (u32 i=0;i<data_->taskMessages();++i) {
            const bool paid=data_->hasReply(i);
            if (page==index++) return ThreadPage{i,false,paid?0u:i+1};
            if (paid && page==index++) return ThreadPage{i,true,i+1};
        }
        return {};
    }
    u32 pages(const Save& save) const {
        u32 count=save.messages;
        if (data_ && save.invited())
            for (u32 i=0;i<data_->taskMessages();++i) count+=1+u32(data_->hasReply(i));
        return count;
    }
    u32 firstPage(const Save& save) const {
        if (!data_ || !save.invited() || !data_->history.read || !data_->taskMessages()) return 0;
        const auto count=pages(save);
        for (u32 i=3;i<count;++i)
            if (auto page=taskPage(i); page && page->receipt>data_->taskReads()) return i;
        return count-1;
    }
    u32 price(Settings cfg,Venue venue,Activity kind) const {
        if (!data_ || !options_ || venueIndex(venue)>=venues.size()) return 0;
        cfg.clubFees[static_cast<u32>(venue)-1]=options_->base(cfg,venue);
        return cfg.price(venue,kind,data_->level());
    }
    bool offers(Activity kind) const {
        if (kind!=Activity::Private && kind!=Activity::Extra) return true;
        return data_ && data_->qualified() && !data_->exhausted() &&
               options_ && options_->offers(kind);
    }
    const Profession* profession() const { return data_ ? &*data_ : nullptr; }
    const Career* data() const { return data_ ? &data_->history : nullptr; }
    bool pending() const { return dirty_; }
    bool working() const { return attendance_.working(); }
    bool workingAt(Venue id) const { return attendance_.workingAt(id); }
    u64 earnings() const { return attendance_.earnings(); }
protected:
    std::array<Access,venues.size()> access_{};
    std::optional<Profession> data_;
    std::optional<WorkPreferences> options_;
    Attendance attendance_;
    bool dirty_{};
};

class Journal : public WorkStatus {
public:
    explicit Journal(Services& svc) : svc_(svc) {}
    void reset(u64 generation);
    void sync(u32 dt);
    void start(Venue id);
    void complete(Activity service,Person guest,u64 token,u64 now);
    void deposit(u32 dollars,u32 gratuity);
    void stop();
    void markRead();
    void markTaskRead(u32 count);
    void markTaskNotified();
    bool requestAudition(Venue venue);
    bool beginTask(JobTask task);
    void interruptTask();
    bool finishTask(JobTask task);
    bool settleTask(JobTask task,bool confirmed);
    void checkQuota(u64 now,bool offDuty);
    bool returnNotice() const { return notify_ && data_ && !dirty_ && !data_->workedToday(); }
    void notified() { notify_=false; }
    bool exhaustionNotice() const { return exhaustedNow_ && data_ && !dirty_ && data_->exhausted(); }
    void exhaustionShown() { exhaustedNow_=false; }
    bool resetProfession();
    bool prepareInvitation();
    bool acknowledgeInvitation(bool invited);
    bool qos(bool invited) const { return qosAvailable(invited,intro_); }
    bool toggle(Preference option);
    bool setGuests(bool menOnly);
    bool setGroupTips(bool enabled);
    bool setFees(Venue id,Settings::Fees fees);
private:
    Services& svc_;
    JobTask activeTask_{},settling_{};
    std::optional<Introduction> intro_;
    u32 introRetry_{};
    bool recordIntroduction(Introduction value);
    bool recordOptions(const WorkPreferences& desired);
    u32 optionRetry_{};
    u64 generation_{};
    u32 retry_{};
    std::optional<Profession> renewing_;
    bool notify_{},exhaustedNow_{};
    void readProfession();
    void renew();
    void changed();
    bool commit(const Profession& next);
};
}
