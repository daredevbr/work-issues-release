#pragma once

#include "host/PhoneView.hpp"
#include "provider/Onlygram.hpp"

namespace wi::host {
class Phone {
public:
    Phone(provider::Onlygram& api,Services& services,const Text& text,const Settings& cfg)
        : api_(api),svc_(services),text_(text),cfg_(cfg) {}
    void reset();
    void tick(const World& w,Save& save,Journal& journal,u32 dt,u32 technicalDt,PhoneState phone,
              bool visible,bool mayDeliver,bool suspend);
    bool viewing() const { return visit_ || busyPhone_; }
private:
    provider::Onlygram& api_;
    Services& svc_;
    const Text& text_;
    const Settings& cfg_;
    Handset nav_;
    PhonePage content_;
    struct Displayed {
        Handset nav;
        u64 revision{};
        u32 row{};
    } shown_;
    u64 epoch_{},visit_{},page_{},serial_{};
    u32 elapsed_{},retryOpen_{},retryNotice_{},origin_{};
    bool busyPhone_{},leaving_{},pendingNotice_{},pendingOpen_{};
    void dropVisit();
    void deliver(u64 generation,Save& save,Journal& journal,u32 dt);
    void navigate(Key key,u64 generation,Save& save,Journal& journal);
    void consume(const AeOgView& view,const AeOgEvent& event,Save& save,Journal& journal);
    void publish(u64 generation,Save& save,Journal& journal,bool suspend);
};
}
