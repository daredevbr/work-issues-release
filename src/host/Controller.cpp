#include "host/Controller.hpp"

namespace wi::host {
namespace {
void reduce(u32& time,u32 dt) { time=time>dt ? time-dt : 0; }
}
Controller::Controller(Services& svc,Settings cfg,Text& text,u32 seed,
                       std::span<const club::DanceFloor> floors)
    : svc_(svc),defaults_(cfg),cfg_(cfg),text_(text),dialogue_(seed^0xc904e455u),job_(cfg,seed),
      journal_(svc),phone_(client_.phone(),svc,text,defaults_),prompts_(svc.ui,cfg.diagnostics),
      rack_(seed^0x6BE482A1u),floors_(floors) {}

bool Controller::report(std::string_view key) const {
    if (cfg_.diagnostics) log("Notice "+std::string(key));
    return svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_(key));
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
void Controller::CivilRecovery::finish(std::string_view outcome) {
    if (!path.empty()) {
        log("Exit path="+std::string(path)+" result="+std::string(outcome)+
            " reads="+std::to_string(stats.reads)+" gaps="+std::to_string(stats.gaps)+
            " divergent="+std::to_string(stats.divergent)+" actions="+std::to_string(stats.actions)+
            " foreign="+std::to_string(stats.foreign)+" replaced="+std::to_string(replaced)+
            " conflict="+std::to_string(conflict)+" first="+
            std::string(stats.first.empty()?"none":stats.first)+" empty="+std::to_string(stats.empty)+
            " refills="+std::to_string(stats.refills));
    }
    *this={};
}
void Controller::loadWorld(u64 generation) {
    trial_.finish("generation","stop");
    arrival_={};
    civil_.finish("generation");
    // refresh has already invalidated the prior binding. No operation here
    // may use a live reference captured in another generation.
    objective(false);
    meeting_.release(generation);
    permitted_.clear();
    task_={};
    meetingBlocked_=false;
    noticeRetry_=0;
    svc_.clearMessageClock();
    cfg_=defaults_;
    draining_=false;
    prompts_.clear();
    phone_.reset();
    journal_.reset(generation);
    club_.forget();
    approach_.forget();
    sampledTime_=suspended_=false;
    technicalNow_=technicalDt_=0;
    layerSubmitted_=recoatSubmitted_=false;
    lostPlay_.reset();
    pairIndex_=0;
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

void Controller::rest(PhoneState phone) {
    const auto* p=journal_.profession();
    if (!p || !world_.readable || world_.loading || !world_.lucia || !world_.player) return;
    const bool offDuty=!job_.onDuty() && !job_.busy() && !task_.active() &&
        !client_.ticket() && !draining_ && !receipt_ && !closet_.busy() && !save_.recovering();
    // Only the calendar matters. A mission or a cutscene can advance it.
    // A live service, return, wardrobe recovery or payment must settle first.
    if (p->workedToday() && (offDuty || p->needsClock))
        journal_.checkQuota(clockMinute(),offDuty);
    reduce(noticeRetry_,technicalDt_);
    if (!offDuty || noticeRetry_ || !journal_.returnNotice() || !world_.freeRoam || world_.danger ||
        phone!=PhoneState::Closed || phone_.viewing() || !invoke<bool>(n::CAMERA::IS_SCREEN_FADED_IN) ||
        !invoke<bool>(n::CAMERA::IS_GAMEPLAY_CAM_RENDERING) || nat::isCinematicCamRendering()) return;
    if (report("rested")) journal_.notified();
    else noticeRetry_=500;
}

void Controller::exhaustion(PhoneState phone) {
    // Called after interaction handling. Even a command received on this
    // frame, a summary or a newly opened phone has priority over the tip.
    if (!journal_.exhaustionNotice() || noticeRetry_ || svc_.messageActive() ||
        phone!=PhoneState::Closed || phone_.viewing() || prompts_.choosing() ||
        chat_.phase!=Talk::None || receipt_ || task_.active() || !client_.idle() ||
        draining_ || closet_.busy() || job_.busy() || job_.vip() ||
        (!job_.onDuty() && save_.recovering()) || !world_.eligible(cfg_) || world_.loading ||
        svc_.mission() || !invoke<bool>(n::CAMERA::IS_SCREEN_FADED_IN) ||
        !invoke<bool>(n::CAMERA::IS_GAMEPLAY_CAM_RENDERING) || nat::isCinematicCamRendering()) return;
    if (report("exhausted_now")) journal_.exhaustionShown();
    else noticeRetry_=500;
}

bool Controller::awaitingLead() const {
    const auto& who=world_.player;
    return task_.active() && task_.dance() && (task_.returning() || task_.phase==Phase::Scene) &&
           task_.generation==generation_ && world_.readable && !world_.loading &&
           !who.model && task_.owner && task_.owner.a==who.a && task_.owner.b==who.b;
}

bool Controller::suspendWork(bool stopped) {
    // VISE 1.1.0, sweep-misc-remaining-1.0.2.1.md:138. The native
    // returns one BOOL, not a mask. Camera ownership alone proves nothing.
    const bool menu=invoke<bool>(n::MISC::_GET_PAUSE_STATE_FLAGS);
    const bool working=job_.onDuty() || task_.active();
    // A missing model ends the sample before IS_PLAYER_PLAYING was read.
    // Give the bounded return handler its turn. An actual pause or stopped
    // clock still requires the full identity checks below.
    const bool missing=working && !world_.freeRoam && !awaitingLead();
    if (!missing || menu || stopped) lostPlay_.reset();
    else if (!lostPlay_) lostPlay_=gameTime_;
    // IS_PLAYER_PLAYING can fall before the menu flag, or remain low on
    // return. A moving clock with no pause signal gets one short edge only.
    const bool edge=lostPlay_ && gameTime_-*lostPlay_<500;
    if (!menu && !(working && (stopped || edge))) {
        suspended_=false;
        return false;
    }
    approach_.release(world_);
    if (!suspended_) prompts_.afterScene();
    suspended_=true;
    clock_.sample(gameTime_,true);
    technicalDt_=dt_=0;
    if (!working) { civil_.invalidate(); closet_.pauseRestore(); return true; }
    const Person owner=task_.active()?task_.owner:job_.owner();
    const Person guest=job_.busy()?job_.run().guest:job_.vip();
    const bool safe=world_.readable && world_.generation==generation_ && !world_.loading &&
        world_.lucia && world_.player==owner && !world_.danger && client_.connected() &&
        !svc_.mission() && !invoke<bool>(n::ANIMSCENE::_IS_CUTSCENE_PLAYING) &&
        !invoke<bool>(n::PLAYER::IS_PLAYER_TELEPORT_ACTIVE) && club_.safeWhilePaused(owner) &&
        (!guest || club_.safeWhilePaused(guest)) &&
        (!dancer_ || job_.run().kind!=Activity::Group || club_.safeWhilePaused(dancer_));
    if (!safe || (client_.ticket() && !client_.renew())) {
        if (task_.active()) endAppointment(false);
        else close(false);
    }
    return true;
}

void Controller::tick(AeRuntimeEntry entry,AeOnlygramEntry phoneEntry) {
    auto loaded=svc_.load();
    const auto previous=client_.state();
    const auto state=client_.refresh(entry,loaded.known ? loaded.generation:0);
    const bool phoneApi=client_.bindPhone(phoneEntry);
    if (cfg_.diagnostics && state!=previous) {
        const char* label=state==provider::Connection::Ready?"ready":
            state==provider::Connection::Busy?"busy":
            state==provider::Connection::Absent?"absent":
            state==provider::Connection::Conflict?"conflict":
            state==provider::Connection::Loading?"loading":"incompatible";
        log(std::string("Adult Enterprise ")+label+" generation="+std::to_string(client_.generation()));
    }
    if (loaded.known && (!loaded_ || loaded.generation!=generation_)) loadWorld(loaded.generation);
    if (loaded.known && civil_.owner &&
        (loaded.save.model!=civil_.owner.model || loaded.save.street!=civil_.street)) {
        // store() may succeed but its immediate readback may be unavailable.
        // A clean readback is expected only if we just confirmed the outfit.
        if (civil_.retiring && loaded.save.invited() && !loaded.save.recovering()) civil_.finish("readback");
        else {
            civil_.conflict=true;
            loaded.known=false;
        }
    }
    save_=std::move(loaded.save);
    world_=club_.sample(svc_,loaded,cfg_.blockWithJason);
    auto now=invoke<u32>(n::MISC::GET_GAME_TIMER);
    const bool stopped=sampledTime_ && now==gameTime_;
    // A long active frame still consumes the response budget. PlayClock
    // intentionally discards these gaps for earnings and user input.
    technicalDt_=sampledTime_ && !suspended_ && loaded.known ? now-gameTime_:0;
    sampledTime_=true;
    gameTime_=now;
    if (trial_.active) trial_.elapsed=now-trial_.start;
    dt_=clock_.sample(now,!loaded.known || !world_.player);
    const auto language=invoke<u32>(n::LOCALIZATION::GET_CURRENT_LANGUAGE);
    if (language!=language_) { phone_.reset(); prompts_.clear(); language_=language; }
    text_.select(save_.language==Language::Auto?cfg_.language:save_.language,language);
    // One sample per tick for the invitation, free dance and interaction gates.
    const auto phone=loaded.known ? svc_.phoneState() : PhoneState::Unavailable;
    if (cfg_.diagnostics && world_.player) {
        reduce(diagnose_,dt_);
        if (!diagnose_) {
            club_.describe(world_);
            if (world_.inside) {
                log("Club invited="+std::to_string(save_.invited())+" duty="+std::to_string(job_.onDuty())+
                    " available="+std::to_string(available())+" phone="+std::to_string(static_cast<int>(phone))+
                    " app="+std::to_string(phone_.viewing())+" reception="+std::to_string(atDesk())+
                    " recovery="+std::to_string(save_.recovering()));
            }
            diagnose_=5000;
        }
    }
    if (!loaded.known) {
        appsReady_=false;
        if (!toldSave_) { log("Save state unavailable. No write or payment allowed."); toldSave_=true; }
        objective(false);
        if (task_.active()) endAppointment(false);
        else if (job_.onDuty()) close(false);
        meeting_.release(0);
        if (closet_.busy()) closet_.reset();
        civil_.invalidate();
        phone_.reset();
        prompts_.clear();
        drain();
        return;
    }
    toldSave_=false;
    if (suspendWork(stopped)) return;
    technicalNow_+=technicalDt_;
    svc_.advanceMessages(technicalDt_);
    journal_.sync(technicalDt_);
    meeting_.drain(generation_);
    if (const auto& options=journal_.options()) {
        cfg_.menOnly=options->menOnly(defaults_);
        cfg_.groupTips=options->groupTips(defaults_);
        job_.setGroupTips(cfg_.groupTips);
    }
    rest(phone);
    reduce(quiet_,dt_);
    reduce(retryDress_,technicalDt_);
    reduce(recentMs_,dt_);
    if (!recentMs_) recent_={};
    const bool eligible=world_.eligible(cfg_);
    // Keep the directory current even across town. Do not call door setters,
    // request the interior, or carry a previous save's closure into this one.
    reduce(doorMs_,technicalDt_);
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
    approach_.tick(world_,club_,job_,dt_,!task_.active() && client_.connected() &&
        !draining_ && !closet_.busy() && eligible);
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
    const bool canMeet=!unavailable && eligible && client_.connected() && save_.invited() &&
        task_.ownsWardrobe(save_,world_.player,closet_.entering()) &&
        (!closet_.busy() || task_.preparing());
    objective(canMeet && task_.phase==Phase::Walk && task_.current(world_));
    if (task_.active()) {
        phone_.tick(world_,save_,journal_,dt_,technicalDt_,phone,eligible && appsReady_,false,true);
        // The player handle may still be readable during the return while
        // its model streams. Do not manufacture a World from the old one.
        // Renew only the existing ticket. No action until a full fresh frame.
        const auto& who=world_.player;
        if (awaitingLead() && !unavailable &&
            client_.connected() && save_.invited() && task_.ownsWardrobe(save_,task_.owner,false) &&
            !closet_.busy() && !nat::isPedDeadOrDying(ped(who)) && !svc_.mission()) {
            auto& since=task_.trip.leadGap;
            if (!since) since=technicalNow_;
            if (technicalNow_-*since<technical::returnMs) {
                if (task_.returning()) appointmentReturn(false);
                else appointmentScene(false);
                return;
            }
        }
        appointment(canMeet,phone==PhoneState::Closed && !phone_.viewing());
        return;
    }
    if (job_.onDuty()) {
        if (receipt_ && world_.player==job_.owner() && world_.lucia) verifyCredit(technicalDt_);
        const Check check=job_.check(world_,technicalDt_);
        if (!client_.connected() || check==Check::End || check==Check::ChangedSave) close(false);
        else if (check==Check::OutsideGrace) {
            // A standing pair cannot leave its measured floor even briefly.
            if (job_.busy() && job_.run().kind==Activity::Pair) { finish(Stop::Invalid); return; }
            if (chat_.offer==Activity::Pair) clearTalk();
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
    const bool showApps=world_.lucia &&
                        world_.freeRoam && !world_.danger && appsReady_;
    phone_.tick(world_,save_,journal_,dt_,technicalDt_,phone,showApps,ordinary && !save_.recovering(),
                job_.busy() || draining_ || closet_.busy() || (!job_.vip() && !client_.idle()));
    if (!job_.onDuty() && appointment(canMeet && free && phone==PhoneState::Closed &&
                                      !phone_.viewing() && !quiet_)) return;
    if (job_.onDuty() && cfg_.groupTips) {
        // The provider distinguishes the native dance from other uses of RT.
        const bool nativeDance=ordinary && world_.inside && save_.invited() &&
            !atDesk() && !quiet_ && !recoat_ && chat_.phase==Talk::None &&
            !phone_.viewing() && phone==PhoneState::Closed &&
            client_.dancing(world_.player);
        auto money=job_.observeFloor(dt_,nativeDance);
        if (money) {
            if (!closet_.verify(client_,world_.player)) { close(false); return; }
            if (cfg_.diagnostics) log("Floor tip via INPUT_DANCE.");
            credit(money);
        }
    }
    if (drain()) return;
    if (civil_.manual) { manualRecovery(phone); return; }
    if (!job_.onDuty() && !closet_.entering() && save_.recovering() &&
        (phone!=PhoneState::Closed || phone_.viewing())) {
        prompts_.afterScene();
        closet_.pauseRestore();
        return;
    }
    if (closet_.busy() || (save_.recovering() && !job_.onDuty())) { clothes(); return; }
    if (!eligible || !client_.connected()) { prompts_.clear(); return; }
    if (job_.busy()) { active(); return; }
    if ((!phoneApi && !job_.onDuty()) || !world_.openForWork() || !save_.invited() || (!free && (job_.onDuty() || !atDesk())) ||
        phone==PhoneState::Open || phone_.viewing()) {
        if (job_.vip()) leaveBooth();
        if (chat_.phase!=Talk::None) clearTalk();
        prompts_.clear();
        return;
    }
    if (phone!=PhoneState::Unavailable && greeted_!=world_.venue && !job_.onDuty()) {
        greeted_=world_.venue;
        auto key=club_.site().arrivalKey;
        if (const auto* visit=journal_.profession()) {
            switch (visit->reception(world_.venue)) {
            case Reception::Request: key="trial_desk"; break;
            case Reception::Directions: key="trial_start"; break;
            case Reception::Dance: key="trial_location"; break;
            case Reception::Extra: key="trial_continue"; break;
            case Reception::Review: key="review_location"; break;
            case Reception::Shift: break;
            }
        }
        svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_(key),7.f);
    }
    if (job_.onDuty()) {
        if (recoat_) {
            if (closet_.verify(client_,world_.player)) recoat_=0;
            else {
                reduce(recoat_,technicalDt_);
                if (!recoat_) { report("outfit_failed"); close(false); }
                else if (!recoatSubmitted_) recoatSubmitted_=closet_.layer(client_,world_.player,true);
                return;
            }
        }
        reduce(verifyMs_,technicalDt_);
        if (!verifyMs_) {
            if (!closet_.verify(client_,world_.player)) { close(false); return; }
            verifyMs_=1500;
        }
    }
    if (phone==PhoneState::Unavailable) {
        // Neither release a held reservation nor accept a stale prompt. Use
        // the same neutral-input barrier as a return from a scene.
        prompts_.afterScene();
        return;
    }
    if (!quiet_) {
        if (chat_.phase!=Talk::None) talk();
        else idle();
    }
    exhaustion(phone);
}

bool Controller::atDesk() const {
    return world_.openForWork() && club_.atReception(world_,cast_.desk);
}
void Controller::desk() {
    // Validate the same attendant before clearTalk discards the live cast.
    const bool admitted=atDesk() && club_.access(club_.site())==Access::Open;
    const auto clerk=cast_.desk;
    const auto counter=club_.receptionPost(world_,clerk);
    clearTalk();
    if (!admitted) return;
    if (cfg_.diagnostics) log(job_.onDuty()?"Reception: clock out":"Reception: clock in");
    if (job_.onDuty()) { close(true); return; }
    if (cfg_.blockWithJason && world_.jasonInside) { report("no_jason"); return; }
    if (!available()) { report("not_ready"); return; }
    const auto* state=journal_.profession();
    if (!state || !journal_.options()) { report("data_error"); return; }
    const auto route=state->reception(world_.venue);
    if (route!=Reception::Shift) {
        if (world_.venue!=Venue::Hearts || route==Reception::Directions) {
            report(route==Reception::Dance?"trial_location":route==Reception::Extra?"trial_continue":"trial_start");
            return;
        }
        if (counter==ReceptionPost::None || save_.recovering() || !meeting::eligible(world_,cfg_)) return;
        if (route==Reception::Request && !journal_.requestAudition(world_.venue)) {
            report("save_error");
            return;
        }
        if (!task_.book(world_,counter,clerk,journal_.profession()->pendingTask())) return;
        prompts_.afterScene();
        if (task_.preparing()) registerVisit();
        return;
    }
    startShift();
}
bool Controller::startOutfit() {
    if (!closet_.stage(world_,save_,client_,rack_)) return false;
    civil_.stats={};
    if (cfg_.diagnostics) log("Reception: waiting for the civil outfit and wardrobe.");
    svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_(task_.preparing()?"meet_change":"changing"),3.f);
    return true;
}
void Controller::startShift() {
    if (svc_.wallet.read()<0) { report("no_payment"); return; }
    if (!startOutfit()) { report("outfit_failed"); return; }
    line(club_.site().clockInGroup);
}

// No equipment commands in this state. A complete return of the original
// can still resolve itself. Keeping an alternative requires the notice,
// a subsequent change of actual civil clothing, and a fresh command.
void Controller::manualRecovery(PhoneState phone) {
    auto& r=civil_;
    auto suspend=[&] { r.invalidate(); prompts_.afterScene(); };
    if (!r.owner || world_.player!=r.owner || world_.generation!=generation_ ||
        !world_.lucia || !world_.readable || world_.loading || !world_.freeRoam || world_.danger ||
        !client_.idle() || client_.generation()!=generation_ || !save_.recovering() ||
        save_.model!=r.owner.model || save_.street!=r.street || phone!=PhoneState::Closed ||
        phone_.viewing() || !Prompts::focused() || svc_.mission() || !Services::wearerAlive(r.owner) ||
        !Services::wearerReady(r.owner) || !invoke<bool>(n::CAMERA::IS_SCREEN_FADED_IN) ||
        !invoke<bool>(n::CAMERA::IS_GAMEPLAY_CAM_RENDERING) || nat::isCinematicCamRendering()) {
        suspend();
        return;
    }
    reduce(r.next,technicalDt_);
    if (r.next && !prompts_.showing()) return;
    r.next=160;
    auto worn=client_.read(r.owner);
    const bool original=worn && wardrobe::sameInventory(*worn,r.street);
    if (!r.shown && !original && !retryDress_ && !svc_.messageActive()) {
        if (svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_("restore_choice"),10.f)) {
            r.shown=true;
            r.refused=worn ? worn : r.stats.last;
            suspend();
            log("Wardrobe path=recovery first="+std::string(r.stats.first.empty()?"unknown":r.stats.first)+
                " result=choice refills="+std::to_string(r.stats.refills));
        } else retryDress_=500;
    }
    if (!worn) { suspend(); r.next=160; return; }
    if (r.shown && !r.refused) r.refused=*worn;
    if (!original && (!r.shown || !r.refused || !wardrobe::changedCivil(*worn,*r.refused,r.street))) {
        r.reads=0;
        prompts_.afterScene();
        return;
    }
    if (!r.reads || !wardrobe::sameInventory(*worn,r.observed)) {
        prompts_.afterScene();
        r.observed=*worn;
        r.reads=0;
        r.since=technicalNow_;
    }
    if (++r.reads<3 || technicalNow_-r.since<750 || retryDress_) return;
    if (!original) {
        const bool visible=prompts_.showing();
        if (!prompts_.target(text_("restore_keep"),technicalDt_,r.owner) || !visible) return;
    }
    // Re-read under the same command, including the durable copy, before
    // committing. A changed owner, garment, save or world cancels consent.
    const auto check=svc_.load();
    const auto final=client_.read(r.owner);
    if (!Prompts::focused() || !check.known || check.generation!=generation_ || check.save!=save_ ||
        !Services::wearerAlive(r.owner) || !Services::wearerReady(r.owner) ||
        !final || !wardrobe::sameInventory(*final,r.observed)) {
        suspend();
        return;
    }
    Save clean{save_.messages,0,{},save_.language};
    r.retiring=true;
    if (!svc_.store(generation_,clean)) {
        report("save_error");
        retryDress_=4000;
        suspend();
        return;
    }
    save_=std::move(clean);
    r.finish(original?"restored":"chosen");
    clearTalk();
    prompts_.afterScene();
}

void Controller::clothes() {
    prompts_.clear();
    const bool visit=task_.phase==Phase::Changing;
    // The counter is required at the moment of acceptance. Streaming can
    // outlast the walk to the floor. Abort on a real exit or interruption.
    if (closet_.entering() && (!world_.eligible(cfg_) || !available() || !world_.openForWork() ||
                               closet_.venue()!=world_.venue)) {
        if (cfg_.diagnostics) log("Wardrobe interrupted before shift opened.");
        if (visit) endAppointment(true,"meet_locked");
        else closet_.reset();
        return;
    }
    if (!world_.lucia || !world_.freeRoam || world_.danger || !available() ||
        (civil_.owner && civil_.owner!=world_.player)) {
        if (civil_.owner && world_.player && civil_.owner!=world_.player) civil_.replaced=true;
        closet_.pauseRestore();
        return;
    }
    if (!closet_.busy()) {
        if (retryDress_ || !save_.recovering() || save_.model!=world_.player.model) return;
        if (!civil_.owner) {
            civil_.owner=world_.player;
            civil_.street=save_.street;
            civil_.path=wardrobe::workTop(save_.street)?"legacy":"reload";
        }
        if (!civil_.warned && wardrobe::workTop(save_.street)) {
            civil_.warned=true;
            report("restore_manual");
        }
        closet_.restore(world_.player,save_,generation_);
    }
    const bool entering=closet_.entering();
    const auto result=closet_.tick(technicalDt_,world_,save_,svc_,client_,cfg_.diagnostics,&civil_.stats);
    if (entering && save_.recovering() && !civil_.owner) {
        civil_.owner=world_.player;
        civil_.street=save_.street;
        civil_.path=visit?"meeting":"entry";
    }
    if (entering && result!=Dress::Pending) {
        const auto first=civil_.stats.first;
        log("Wardrobe path="+std::string(visit?"meeting":"desk")+" first="+
            std::string(first.empty()?"none":first)+" result="+
            (result==Dress::Dressed?"equipped":result==Dress::SaveFailed?"save":
             result==Dress::NotReady?"prepare":result==Dress::Incomplete?"partial":"refused"));
        if (result==Dress::Dressed) civil_.stats={};
    }
    // Same live application, different destination. A visit can never
    // clock in, create a shift receipt or consume a service allowance.
    if (result==Dress::ResidualTop) {
        report("restore_manual");
        if (visit) endAppointment(false);
        prompts_.afterScene();
        return;
    }
    if (visit) { appointmentDress(result); return; }
    switch (result) {
    case Dress::Dressed:
        if (job_.open(world_,save_.invited(),entering,true)) {
            journal_.start(job_.venue());
            const auto* state=journal_.profession();
            job_.setExhausted(!state || state->exhausted());
            for (const auto& actor:club_.customers(world_,cfg_.menOnly)) job_.affinity(actor);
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
        civil_.finish(civil_.warned?"chosen":"restored");
        if (cfg_.diagnostics) log("Original clothes restored and verified.");
        clearTalk();
        prompts_.afterScene();
        break;
    case Dress::SaveFailed:
        civil_.retiring=!entering;
        report("save_error"); retryDress_=4000; break;
    case Dress::Incomplete:
    case Dress::NotReady:
    case Dress::Failed:
        if (entering) { report("outfit_failed"); break; }
        if (++civil_.failures>=2 || civil_.stats.refills>=2) {
            civil_.manual=true;
            prompts_.afterScene();
        } else {
            report("restore_failed");
            retryDress_=5000;
        }
        break;
    default: break;
    }
}

void Controller::close(bool voluntarily) {
    if (!job_.onDuty()) return;
    // Unsafe samples return before ClubWorld can query the interior.
    const bool walkedOut=client_.connected() && world_.player==job_.owner() &&
        world_.eligible(cfg_) && world_.story.allows(job_.venue()) && !world_.inside;
    civil_.path=voluntarily?"desk":walkedOut?"walk":"auto";
    approach_.release(world_);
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
    approach_.release(world_);
    objective(false);
    if (task_.active()) endAppointment(false);
    else if (job_.onDuty()) close(false);
    client_.disconnect();
    trial_.finish("shutdown","stop");
    civil_.finish("shutdown");
    meeting_.release(world_.readable?world_.generation:0,true);
    club_.release();
    closet_.reset();
    prompts_.clear();
    phone_.reset();
}
}
