#include "host/Phone.hpp"
#include "host/PhoneArt.hpp"

#include <algorithm>
#include <array>

namespace wi::host {
namespace {
bool canShowInvitation(PhoneState phone) {
    // The camera can still be establishing the scene after free roam starts.
    return phone==PhoneState::Closed && invoke<bool>(n::CAMERA::IS_SCREEN_FADED_IN) &&
           invoke<bool>(n::CAMERA::IS_GAMEPLAY_CAM_RENDERING) &&
           !nat::isCinematicCamRendering();
}
Key action(u32 kind) {
    switch (kind) {
    case AE_OG_UP: return Key::Up;
    case AE_OG_DOWN: return Key::Down;
    case AE_OG_ACCEPT: return Key::Accept;
    case AE_OG_BACK: return Key::Back;
    case AE_OG_LANGUAGE: return Key::Language;
    default: return Key::None;
    }
}
}

void Phone::dropVisit() {
    visit_=page_=origin_=retryOpen_=0;
    leaving_=pendingOpen_=false;
    content_={};
    nav_={};
    shown_={};
}

void Phone::reset() {
    api_.withdraw();
    dropVisit();
    busyPhone_=pendingNotice_=false;
    elapsed_=retryNotice_=0;
}

void Phone::deliver(u64 generation,Save& save,Journal& journal,u32 dt) {
    elapsed_+=dt;
    if (elapsed_<(save.messages?4900u:2500u)) return;
    elapsed_=0;
    if (!journal.prepareInvitation()) return;
    Save next=save;
    ++next.messages;
    if (!svc_.store(generation,next)) {
        log("Invitation not recorded. Waiting for the active save.");
        return;
    }
    save=std::move(next);
    if (save.messages==1) pendingNotice_=true;
    if (cfg_.diagnostics) log("Onlygram stage "+std::to_string(save.messages));
}

void Phone::navigate(Key key,u64 generation,Save& save,Journal& journal) {
    const auto& opts=journal.options();
    const auto messages=journal.pages(save);
    if (key==Key::Accept && nav_.inQoS() && nav_.row()<content_.choices.size() &&
        (content_.choices[nav_.row()].flags&AE_OG_DISABLED)) return;
    const auto result=nav_.press(key,messages);
    bool saved=true;
    if (result==Navigation::Close) {
        // The link keeps the inbox visit but switches its destination to the grid.
        leaving_=api_.leave(visit_,page_,nav_.inQoS()?AE_OG_EXIT:AE_OG_RETURN);
    } else if (result==Navigation::Toggle) {
        if (!nav_.row() && (!cfg_.phoneTile || !save.invited())) return;
        saved=journal.toggle(preferences[nav_.row()]);
    } else if (result==Navigation::Guests && opts) {
        saved=journal.setGuests(!opts->menOnly(cfg_));
    } else if (result==Navigation::Tips && opts) {
        saved=journal.setGroupTips(!opts->groupTips(cfg_));
    } else if (result==Navigation::Edit && opts) {
        nav_.edit(opts->base(cfg_,venues[nav_.club()].id));
    } else if (result==Navigation::Save) {
        saved=journal.setFees(venues[nav_.club()].id,nav_.fees());
        if (saved) nav_.press(Key::Back,messages);
    } else if (result==Navigation::Reset) {
        if (!save.invited() || save.recovering() || !journal.resetProfession()) {
            svc_.say(text_("save_error"));
            return;
        }
        pendingNotice_=true;
        nav_.open(App::QoS);
    } else if (result==Navigation::Language) {
        Save next=save;
        next.language=save.language==Language::Auto?Language::Portuguese:
            save.language==Language::Portuguese?Language::English:Language::Auto;
        if (svc_.store(generation,next)) save=std::move(next);
        else svc_.say(text_("save_error"));
    }
    if (!saved) svc_.say(text_("options_error"));
}

void Phone::consume(const AeOgView& view,const AeOgEvent& event,Save& save,Journal& journal) {
    if (event.generation!=view.generation) return;
    busyPhone_=(event.state&(AE_OG_VIEWING|AE_OG_RELEASING|AE_OG_PHONE_OPEN))!=0;
    // A live status update may have refreshed a detail after AE sampled B.
    // Honor that physical Back only on the same logical page and selection.
    // All other actions, including Accept on a Back row, expire with the page.
    const bool priorBack=event.kind==AE_OG_BACK && shown_.revision &&
        shown_.revision==event.page && event.page+1==view.page &&
        shown_.row==event.row && shown_.nav==nav_ && event.row==view.selected;
    if (view.page && (event.state&AE_OG_VIEWING)) shown_={nav_,view.page,view.selected};
    if (!event.kind || !event.visit || event.serial<=serial_) return;
    serial_=event.serial;
    if (event.kind==AE_OG_CLOSED || event.kind==AE_OG_LOST) {
        if (event.visit==visit_) dropVisit();
        return;
    }
    if ((view.flags&AE_OG_SUSPEND) || leaving_ || !(event.state&AE_OG_VIEWING) ||
        (event.state&AE_OG_RELEASING)) return;
    if (event.kind==AE_OG_OPEN) {
        if (visit_ || event.page || event.row || (event.origin==AE_OG_INBOX && !save.messages) ||
            (event.origin!=AE_OG_INBOX && (event.origin!=AE_OG_SHORTCUT || !view.shortcut))) return;
        visit_=event.visit;
        origin_=event.origin;
        nav_.open(origin_==AE_OG_INBOX?App::Onlygram:App::QoS,journal.firstPage(save));
        if (origin_==AE_OG_INBOX && !journal.acknowledgeInvitation(save.invited())) {
            pendingOpen_=true;
            retryOpen_=2000;
        }
        return;
    }
    if (!view.page || event.visit!=view.visit || event.origin!=origin_ ||
        (!priorBack && (event.page!=view.page || event.row!=view.selected))) return;
    navigate(action(event.kind),view.generation,save,journal);
}

void Phone::publish(u64 generation,Save& save,Journal& journal,bool suspend) {
    AeOgView view{};
    view.size=sizeof(view);
    view.channel=AE_OG_WI;
    view.generation=generation;
    view.language=text_.portuguese()?AE_LANG_PT:AE_LANG_EN;
    const auto name=phoneLabel(text_("name"),96);
    const auto* p=journal.profession();
    const auto preview=save.messages?phoneLabel(text_(p && p->taskMessages()?"work_call":"invitation"),192):"";
    view.name=name.c_str();
    view.preview=preview.c_str();
    view.flags=AE_OG_LANGUAGE_KEY;
    if (!save.messages) view.flags|=AE_OG_NO_THREAD;
    else if (!p || !p->history.read || p->taskUnread()) view.flags|=AE_OG_UNREAD;
    if (suspend) view.flags|=AE_OG_SUSPEND;
    AeOgShortcut shortcut{};
    const auto label=phoneLabel(text_("qos"),64);
    // A hidden tile must always have a recovery link. Keep it published
    // until the invitation is complete and during the originating visit.
    if (!save.invited() || origin_==AE_OG_SHORTCUT ||
        (cfg_.phoneTile && (!journal.options() || journal.options()->enabled(Preference::QoSShortcut)))) {
        view.flags|=AE_OG_UNLOCKED;
        static_assert(sizeof(art::Pixels)==AE_OG_ICON_BYTES);
        shortcut={label.c_str(),art::shortcutIcon().data(),AE_OG_ICON_BYTES,1};
        view.shortcut=&shortcut;
    }
    if (visit_ && nav_.inQoS()) view.flags|=AE_OG_UNLOCKED|AE_OG_APP;

    std::array<AeOgRow,AE_OG_MAX_ROWS> rows{};
    std::array<AeOgBubble,AE_OG_MAX_BUBBLES> bubbles{};
    if (visit_) {
        if (!leaving_) {
            auto current=PhoneView{nav_,text_,cfg_,save,journal}.compose();
            if (!page_ || current!=content_) {
                content_=std::move(current);
                ++page_;
            }
        }
        if (content_.choices.size()>rows.size() || content_.messages.size()>bubbles.size()) {
            reset();
            return;
        }
        view.visit=visit_;
        view.page=page_;
        view.title=content_.title.c_str();
        view.subtitle=content_.subtitle.c_str();
        view.body=content_.body.c_str();
        view.hint=content_.hint.c_str();
        view.selected=content_.selected;
        if (content_.progress) {
            view.flags|=AE_OG_PROGRESS;
            view.reserved=*content_.progress;
        }
        for (const auto& r:content_.choices)
            rows[view.rowCount++]={r.id,r.flags,r.label.c_str(),r.detail.c_str()};
        for (const auto& b:content_.messages)
            bubbles[view.bubbleCount++]={u32(b.outgoing),0,b.text.c_str()};
        if (view.rowCount) view.rows=rows.data();
        if (view.bubbleCount) view.bubbles=bubbles.data();
    }
    AeOgEvent event{};
    if (api_.present(view,event)!=AE2_OK) {
        api_.withdraw();
        dropVisit();
        // Onlygram has no current event. The independent phone state remains
        // with the controller, including the possibility of no reading.
        busyPhone_=false;
        return;
    }
    // A failed or revoked publication never counts as displaying the last beat.
    if (!suspend && !leaving_ && view.page && event.generation==generation &&
        (event.state&AE_OG_VIEWING) && !(event.state&AE_OG_RELEASING) && !nav_.inQoS()) {
        if (nav_.page()==2) journal.markRead();
        if (auto part=journal.taskPage(nav_.page()); part && part->receipt)
            journal.markTaskRead(part->receipt);
    }
    consume(view,event,save,journal);
}

void Phone::tick(const World& w,Save& save,Journal& journal,u32 dt,u32 technicalDt,PhoneState phone,
                 bool visible,bool mayDeliver,bool suspend) {
    if (epoch_!=api_.epoch()) {
        dropVisit();
        busyPhone_=false;
        epoch_=api_.epoch();
        serial_=0;
    }
    if (!visible || !api_.connected()) { reset(); return; }
    const bool first=!save.messages;
    const bool notify=(first || pendingNotice_) && mayDeliver && canShowInvitation(phone);
    if (first && !notify) elapsed_=0;
    else if (mayDeliver && !save.invited()) deliver(w.generation,save,journal,dt);
    retryNotice_-=std::min(retryNotice_,technicalDt);
    const bool invitation=pendingNotice_ && notify;
    const bool task=mayDeliver && save.invited() && journal.profession() &&
                    journal.profession()->taskNotice() && canShowInvitation(phone);
    if (!retryNotice_ && (invitation || task)) {
        if (!svc_.notice(VISE_GAMEUI_NOTICE_TOAST,"",text_("new_message"),5.4f)) retryNotice_=500;
        else {
            if (invitation) pendingNotice_=false;
            if (task) journal.markTaskNotified();
        }
    }
    if (pendingOpen_ && !suspend && !leaving_) {
        retryOpen_-=std::min(retryOpen_,technicalDt);
        if (!retryOpen_) {
            pendingOpen_=!journal.acknowledgeInvitation(save.invited());
            retryOpen_=2000;
        }
    }
    publish(w.generation,save,journal,suspend);
}
}
