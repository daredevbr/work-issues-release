#include "host/Controller.hpp"

namespace wi::host {
namespace {
void reduce(u32& time,u32 dt) { time=time>dt ? time-dt : 0; }
}
Controller::Controller(Services& svc,Settings cfg,Text& text,u32 seed)
    : svc_(svc),cfg_(cfg),text_(text),dialogue_(seed^0xc904e455u),job_(cfg,seed),
      journal_(svc),phone_(client_.phone(),svc,text,cfg),prompts_(svc.ui,cfg.diagnostics),rack_(seed^0x6BE482A1u) {}

void Controller::report(std::string_view key) const {
    if (cfg_.diagnostics) log("Notice "+std::string(key));
    svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_(key));
}
void Controller::line(std::string_view group,int ms) { svc_.say(text_.line(group,dialogue_()),ms); }
bool Controller::available() const {
    return !draining_ && (client_.idle() || (client_.held() && job_.vip() && !job_.busy()));
}
void Controller::clearTalk() {
    if (!job_.busy() && !job_.vip() && !draining_) club_.release();
    prompts_.clear();
    chat_={};
    cast_={};
    scan_=0;
    quiet_=300;
}
void Controller::loadWorld(u64 generation) {
    // refresh has already invalidated the prior binding. No operation here
    // may use a live reference captured in another generation.
    draining_=false;
    prompts_.clear();
    phone_.reset();
    journal_.reset(generation);
    club_.forget();
    closet_.reset();
    rack_.reset(svc_.lastLook(generation));
    job_.close();
    receipt_={};
    cast_={};
    chat_={};
    dancer_=recent_={};
    scan_=quiet_=recentMs_=diagnose_=retryDress_=recoat_=verifyMs_=0;
    toldBridge_=toldSave_=returnAfterDrain_=false;
    appsReady_=false;
    greeted_=Venue::None;
    doorMs_=0;
    generation_=generation;
    loaded_=true;
    clock_={};
    if (cfg_.diagnostics) log("New save generation "+std::to_string(generation));
}

void Controller::tick() {
    auto loaded=svc_.load();
    const auto module=GetModuleHandleW(AE_MODULE);
    const auto entry=proc<AeRuntimeEntry>(module,AE_ENTRY);
    const auto previous=client_.state();
    const auto state=client_.refresh(entry,loaded.known ? loaded.generation:0);
    const bool phoneApi=client_.bindPhone(proc<AeOnlygramEntry>(module,AE_OG_ENTRY));
    if (cfg_.diagnostics && state!=previous) {
        const char* label=state==provider::Connection::Ready?"ready":
            state==provider::Connection::Busy?"busy":
            state==provider::Connection::Absent?"absent":
            state==provider::Connection::Conflict?"conflict":
            state==provider::Connection::Loading?"loading":"incompatible";
        log(std::string("Adult Enterprise ")+label+" generation="+std::to_string(client_.generation()));
    }
    if (loaded.known && (!loaded_ || loaded.generation!=generation_)) loadWorld(loaded.generation);
    save_=std::move(loaded.save);
    world_=club_.sample(svc_,loaded,cfg_.blockWithJason);
    auto now=invoke<u32>(n::MISC::GET_GAME_TIMER);
    dt_=clock_.sample(now,!loaded.known || !world_.player);
    const auto language=invoke<u32>(n::LOCALIZATION::GET_CURRENT_LANGUAGE);
    if (language!=language_) { phone_.reset(); prompts_.clear(); language_=language; }
    text_.select(save_.language==Language::Auto?cfg_.language:save_.language,language);
    if (cfg_.diagnostics && world_.player) {
        reduce(diagnose_,dt_);
        if (!diagnose_) {
            club_.describe(world_);
            if (world_.inside) {
                log("Club invited="+std::to_string(save_.invited())+" duty="+std::to_string(job_.onDuty())+
                    " available="+std::to_string(available())+" phone="+std::to_string(svc_.phoneOpen())+
                    " app="+std::to_string(phone_.viewing())+" reception="+std::to_string(atDesk())+
                    " recovery="+std::to_string(save_.recovering()));
            }
            diagnose_=5000;
        }
    }
    if (!loaded.known) {
        appsReady_=false;
        if (!toldSave_) { log("Save state unavailable. No write or payment allowed."); toldSave_=true; }
        if (job_.onDuty()) close(false);
        if (closet_.busy()) closet_.reset();
        phone_.reset();
        prompts_.clear();
        drain();
        return;
    }
    toldSave_=false;
    journal_.sync(dt_);
    reduce(quiet_,dt_);
    reduce(retryDress_,dt_);
    reduce(recentMs_,dt_);
    if (!recentMs_) recent_={};
    const bool eligible=world_.eligible(cfg_);
    // Keep the directory current even across town. Do not call door setters,
    // request the interior, or carry a previous save's closure into this one.
    reduce(doorMs_,dt_);
    if (eligible) {
        for (const auto& site:club::layouts) if (!site.entranceDoors.empty()) {
            const Access previousAccess=journal_.access(site.id);
            const bool allowed=world_.story.allows(site.id);
            // Check story changes every frame, poll the physical lock at 1 Hz.
            // On the first eligible frame always require a fresh door reading.
            if (!allowed && previousAccess==Access::StoryLocked) continue;
            if (allowed && doorMs_ && previousAccess!=Access::StoryLocked) continue;
            const auto status=allowed ? club_.access(site) : Access::StoryLocked;
            if (cfg_.diagnostics && status!=previousAccess)
                log("QoS "+std::string(venues[venueIndex(site.id)].name)+" access="+
                    (status==Access::Open?"open":status==Access::Closed?"closed":
                     status==Access::StoryLocked?"story":"unknown"));
            journal_.access(site.id,status);
        }
        if (!doorMs_) doorMs_=1000;
    } else doorMs_=0;
    if (world_.inside) world_.accepting=journal_.access(world_.venue)==Access::Open;
    const bool free=available();
    if (!world_.inside && world_.player && !club::locate(position(world_.player))) greeted_=Venue::None;
    const bool conflict=state==provider::Connection::Conflict;
    const bool unavailable=!phoneApi || conflict || state==provider::Connection::Absent || state==provider::Connection::Incompatible;
    // The two apps belong to the save, not to an individual open() handle.
    // Keep the original tiles on a transient Loading/Busy sample. Delivery
    // and work actions still require the current connection on this frame.
    if (unavailable) appsReady_=false;
    else if (state==provider::Connection::Ready) appsReady_=true;
    if (!unavailable) toldBridge_=false;
    if (unavailable && eligible && !toldBridge_) {
        report(conflict?"provider_conflict":"bridge_error");
        log(conflict?"Adult Enterprise reported a module conflict. Restart after repair.":
            "Adult Enterprise missing or incompatible. Expected ABI 2.");
        toldBridge_=true;
    }
    if (job_.onDuty()) {
        if (receipt_ && world_.player==job_.owner() && world_.lucia) verifyCredit(dt_);
        const Check check=job_.check(world_,dt_);
        if (!client_.connected() || check==Check::End || check==Check::ChangedSave) close(false);
        else if (check==Check::OutsideGrace) {
            // Keep the lease during a transient loss of interior data, but
            // discard that interval. Do not settle an out-of-club result.
            prompts_.clear();
            if (draining_) drain();
            else if (client_.ticket()) {
                auto sample=client_.observe();
                if (!sample || sample->terminal() || sample->status.stage==AE_HELD) {
                    if (cfg_.diagnostics) log("Activity lost the venue before a receipt.");
                    if (job_.busy()) finish(Stop::Invalid);
                    else if (job_.vip()) leaveBooth();
                }
            }
            return;
        } else if (job_.vip() && !job_.busy() && !draining_ && !maintainReservation()) {
            leaveBooth();
            return;
        }
    }
    const bool ordinary=!unavailable && eligible && free && !job_.busy() && !closet_.busy() && !draining_;
    const bool showApps=world_.lucia && world_.story.unlocked(cfg_.gate) &&
                        world_.freeRoam && !world_.danger && appsReady_;
    phone_.tick(world_,save_,journal_,dt_,showApps,ordinary && !save_.recovering(),
                job_.busy() || draining_ || closet_.busy() || (!job_.vip() && !client_.idle()));
    if (job_.onDuty() && cfg_.groupTips) {
        // The provider distinguishes the native dance from other uses of RT.
        const bool nativeDance=ordinary && world_.inside && save_.invited() &&
            !atDesk() && !quiet_ && !recoat_ && chat_.phase==Talk::None &&
            !phone_.viewing() && !svc_.phoneOpen() &&
            client_.dancing(world_.player);
        auto money=job_.observeFloor(dt_,nativeDance);
        if (money) {
            if (!closet_.verify(client_,world_.player)) { close(false); return; }
            if (cfg_.diagnostics) log("Floor tip via INPUT_DANCE.");
            credit(money);
        }
    }
    if (drain()) return;
    if (closet_.busy() || (save_.recovering() && !job_.onDuty())) { clothes(); return; }
    if (!eligible || !client_.connected()) { prompts_.clear(); return; }
    if (job_.busy()) { active(); return; }
    if ((!phoneApi && !job_.onDuty()) || !world_.openForWork() || !save_.invited() || (!free && (job_.onDuty() || !atDesk())) ||
        svc_.phoneOpen() || phone_.viewing()) {
        if (job_.vip()) leaveBooth();
        if (chat_.phase!=Talk::None) clearTalk();
        prompts_.clear();
        return;
    }
    if (greeted_!=world_.venue && !job_.onDuty()) {
        greeted_=world_.venue;
        svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_(club_.site().arrivalKey),7.f);
    }
    if (job_.onDuty()) {
        if (recoat_) {
            if (closet_.verify(client_,world_.player)) recoat_=0;
            else {
                closet_.layer(client_,world_.player,true);
                reduce(recoat_,dt_);
                if (!recoat_) { report("outfit_failed"); close(false); }
                return;
            }
        }
        reduce(verifyMs_,dt_);
        if (!verifyMs_) {
            if (!closet_.verify(client_,world_.player)) { close(false); return; }
            verifyMs_=1500;
        }
    }
    if (quiet_) return;
    if (chat_.phase!=Talk::None) talk();
    else idle();
}

bool Controller::atDesk() const {
    return world_.openForWork() && club_.site().reception(position(world_.player));
}
void Controller::desk() {
    clearTalk();
    if (!atDesk() || club_.access(club_.site())!=Access::Open) return;
    if (cfg_.diagnostics) log(job_.onDuty()?"Reception: clock out":"Reception: clock in");
    if (job_.onDuty()) { close(true); return; }
    if (cfg_.blockWithJason && world_.jasonInside) { report("no_jason"); return; }
    if (!available()) { report("not_ready"); return; }
    if (svc_.wallet.read()<0) { report("no_payment"); return; }
    if (!closet_.stage(world_,save_,client_,rack_)) { report("outfit_failed"); return; }
    if (cfg_.diagnostics) log("Reception: outfit snapshot ready, loading wardrobe.");
    svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_("changing"),3.f);
    line(club_.site().clockInGroup);
}

void Controller::clothes() {
    prompts_.clear();
    // The counter is required at the moment of acceptance. Streaming can
    // outlast the walk to the floor. Abort on a real exit or interruption.
    if (closet_.entering() && (!world_.eligible(cfg_) || !available() || !world_.openForWork() ||
                               closet_.venue()!=world_.venue)) {
        if (cfg_.diagnostics) log("Wardrobe interrupted before shift opened.");
        closet_.reset();
        return;
    }
    if (!world_.lucia || !world_.freeRoam || world_.danger || !available()) return;
    if (!closet_.busy()) {
        if (retryDress_ || !save_.recovering() || save_.model!=world_.player.model) return;
        closet_.restore(world_.player,save_,generation_);
    }
    const bool entering=closet_.entering();
    switch (closet_.tick(dt_,world_,save_,svc_,client_,cfg_.diagnostics)) {
    case Dress::Dressed:
        if (job_.open(world_,save_.invited(),entering,true)) {
            journal_.start(job_.venue());
            rack_.worn(closet_.look());
            if (!svc_.rememberLook(generation_,closet_.look().top) && cfg_.diagnostics)
                log("Outfit history available in this session only.");
            if (cfg_.diagnostics) log("Shift opened. Wardrobe snapshot verified. Club="+
                                     std::string(venues[venueIndex(job_.venue())].name));
            line("ready");
            svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_(club_.site().guideKey),7.f);
            clearTalk();
        }
        break;
    case Dress::Restored:
        if (cfg_.diagnostics) log("Original clothes restored and verified.");
        clearTalk();
        break;
    case Dress::SaveFailed:
        report("save_error"); retryDress_=4000; break;
    case Dress::Failed:
        report(entering?"outfit_failed":"restore_failed");
        retryDress_=entering ? 0 : 5000;
        break;
    default: break;
    }
}

void Controller::close(bool voluntarily) {
    if (!job_.onDuty()) return;
    const bool bringBack=world_.inside && world_.venue==job_.venue() &&
        world_.player==job_.owner() && world_.freeRoam && !world_.danger;
    if (client_.ticket()) cancelTicket(bringBack);
    if (voluntarily) line("done");
    if (world_.lucia && world_.readable) {
        svc_.notice(VISE_GAMEUI_NOTICE_TOAST,std::string(venues[venueIndex(job_.venue())].name),
                    text_.amount("summary",job_.earnings()));
    }
    job_.close();
    journal_.stop();
    receipt_={};
    clearTalk();
    recoat_=verifyMs_=0;
    recent_={};
    if (cfg_.diagnostics) log("Shift closed. Pending credits voided.");
}
void Controller::shutdown() {
    if (job_.onDuty()) close(false);
    client_.disconnect();
    club_.release();
    closet_.reset();
    prompts_.clear();
    phone_.reset();
}
}
