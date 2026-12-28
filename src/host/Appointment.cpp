#include "host/Controller.hpp"
#include "provider/Receipt.hpp"

namespace wi::host {
namespace {
std::string group(JobTask task) {
    switch (task) {
    case JobTask::Review6: return "review.6";
    case JobTask::Review11: return "review.11";
    case JobTask::Review16: return "review.16";
    default: return "trial";
    }
}
}

void Controller::TrialTrace::sample(const provider::Sample& reply) {
    if (!active) return;
    const auto& s=reply.status;
    stages|=1u<<s.stage;
    if (s.stage==AE_CLOSING && !held) pre=true;
    if (s.stage==AE_HELD) held=true;
    if (reply.terminal()) {
        rawStage=reply.rawStage;
        rawReason=reply.rawReason;
        stage=s.stage;
        reason=s.reason;
    }
}

void Controller::TrialTrace::finish(std::string_view why,std::string_view destination) {
    if (!active) return;
    // Only closed codes and local observations. 0/0 means no valid terminal.
    // release and outfit: 0 not attempted, 1 refused, 2 accepted.
    using std::to_string;
    log("Trial ms="+to_string(elapsed)+" stages="+to_string(stages)+
        " pre="+to_string(pre)+" held="+to_string(held)+" release="+to_string(release)+
        " raw="+to_string(rawStage)+"/"+to_string(rawReason)+
        " seen="+to_string(stage)+"/"+to_string(reason)+
        " pair="+to_string(u32(last.player))+"/"+to_string(u32(last.guest))+
        " blocked="+to_string(last.blocked)+" outfit="+to_string(outfit)+
        " cause="+std::string(cause.empty()?why:cause)+" to="+std::string(destination)+
        " veto="+std::string(last.veto.empty()?"none":last.veto));
    *this={};
}

// ViceHook (VISE 1.1.0, sdk/compat/vicehook/main.h) commits the overlay
// once per script tick. Keep the tip's upper-left position without posting
// another HUD notice, taking the subtitle channel or touching AE's prompts.
void Controller::lapClock(u32 seconds) {
    if (!seconds || phone_.viewing()) return;
    const auto body=text_(task_.dance()?"lap_return_in":"lap_end_in")+" "+meeting::countdown(seconds);
    drawRect(.035f,.045f,.310f,.042f,0x101218D9u);
    drawText(body.c_str(),.047f,.054f,.017f,0xFFFFFFFFu,0);
}

void Controller::objective(bool show) {
    // VISE 1.1.0, compat/vicehook/include/vise/compat/vicehook_v010.h.
    // A private objective marker, never the player's navigation waypoint.
    if (show==bool(marker_)) return;
    const auto bridge=GetModuleHandleW(L"ViceHook.dll");
    const auto add=proc<int(*)(Vector3,u32)>(bridge,"mapMarkerAdd");
    const auto remove=proc<BOOL(*)(int)>(bridge,"mapMarkerRemove");
    if (show) {
        const auto id=add && remove?add(vector(meeting::sound.anchor.at),0x1857A152u):0;
        marker_=id>0?id:-1;
    } else {
        if (marker_>0 && remove) remove(marker_);
        marker_=0;
    }
}

void Controller::endAppointment(bool notify,std::string_view reason) {
    if (trial_.active && trial_.cause.empty())
        trial_.cause=reason.empty()?"interrupted":reason;
    // A missing guest must not strand the player. AE can restore each
    // participant independently, but ABANDON suppresses both returns.
    objective(false);
    permitted_.clear();
    if (task_.preparing()) closet_.reset();
    if (client_.ticket() && task_.phase!=Phase::Cancel) {
        // Returning already sent RELEASE. Drain that same request once.
        if (task_.phase==Phase::Return) {
            draining_=true;
            // Draining cannot reopen a second timeout on the same release.
            drainMs_=task_.trip.elapsed;
            returnAfterDrain_=false;
        } else cancelTicket(meeting_.canRestore(world_));
        task_.phase=Phase::Cancel;
    }
    journal_.interruptTask();
    if (task_.phase==Phase::Payment) journal_.settleTask(task_.task,false);
    job_.close();
    receipt_={};
    prompts_.afterScene();
    if (!draining_) {
        trial_.finish("interrupted","desk");
        meeting_.release(world_.readable?world_.generation:0);
        task_={};
        quiet_=500;
    }
    if (notify && world_.lucia && world_.readable && world_.freeRoam) {
        if (!reason.empty()) { report(reason); return; }
        const auto* state=journal_.profession();
        const auto pending=state?state->pendingTask():JobTask::None;
        report(pending==JobTask::AuditionPrivate?"resume_lap":
               pending==JobTask::AuditionExtra?"resume_extra":
               pending!=JobTask::None?"resume_review":"meeting_stop");
    }
}

bool Controller::boothExit() {
    // Recovery for a pre-fix save, outside any AE session. Never infer
    // consent from loading in an interior or merely sharing its room key.
    const auto who=ped(world_.player);
    const auto free=[&] {
        return client_.idle() && !job_.onDuty() && !draining_ &&
            meeting_.canLeaveBooth(club_,world_,cfg_) &&
            !invoke<bool>(n::ENTITY::_IS_ENTITY_FROZEN,who) &&
            !invoke<bool>(n::ENTITY::IS_ENTITY_ATTACHED,who);
    };
    if (!nativeExists(n::ENTITY::_IS_ENTITY_FROZEN) || !nativeExists(n::ENTITY::IS_ENTITY_ATTACHED) ||
        !nativeExists(n::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD) ||
        !nativeExists(n::ENTITY::SET_ENTITY_COORDS_NO_OFFSET) || !free()) return false;
    if (!prompts_.target(text_("leave_booth"),technicalDt_)) return true;
    prompts_.afterScene();
    const auto& room=meeting::sound;
    const auto dest=vector(room.anchor.at);
    alignas(16) float z[4]{};
    alignas(16) Vector3 normal{};
    const auto inside=invoke<int>(n::INTERIOR::GET_INTERIOR_FROM_ENTITY,who);
    const auto now=svc_.load();
    if (!inside || inside!=invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,dest) ||
        !invoke<bool>(n::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,dest,z,&normal) ||
        !meeting::safeFloor(z[0],normal.z) || !now.known || now.generation!=generation_ ||
        now.save!=save_ || !free()) {
        report("meeting_stop");
        return true;
    }
    // Same NO_OFFSET signature and surveyed floor as AE game/venue.inl.
    // No freeze, door edits, task clear, payment or write to the journal.
    invoke<void>(n::ENTITY::SET_ENTITY_COORDS_NO_OFFSET,who,dest,FALSE,FALSE,FALSE,-1.f);
    quiet_=500;
    return true;
}

bool Controller::registerVisit() {
    if (!journal_.beginTask(task_.task)) {
        endAppointment(true,"save_error");
        return false;
    }
    if (!task_.preparing() || !startOutfit()) {
        endAppointment(true,"meet_not_ready");
        return false;
    }
    return true;
}

void Controller::counter() {
    if (task_.phase==Phase::ReviewChoice) {
        const auto answer=prompts_.choices({{1,text_("review_meeting")},{2,text_("desk")},
                                            {3,text_("cancel")}},true);
        if (answer==3 || prompts_.failed()) { endAppointment(false); return; }
        if (!answer) return;
        prompts_.afterScene();
        if (!client_.idle()) { endAppointment(true,"meet_locked"); return; }
        if (answer==2) {
            task_={};
            startShift();
        } else if (answer==1 && task_.chooseMeeting()) registerVisit();
        return;
    }
    if (task_.wait>dt_) { task_.wait-=dt_; return; }
    task_.wait=0;
    const auto key=task_.line();
    if (!key.empty()) {
        const auto line=text_(task_.spoken?"player":"hostess")+": "+text_(key);
        ++task_.spoken;
        task_.wait=meeting::speechMs(line);
        svc_.say(line,static_cast<int>(task_.wait));
        return;
    }
    if (!client_.idle()) { endAppointment(true,"meet_locked"); return; }
    if (!task_.leaveDesk()) { endAppointment(true,"meet_locked"); return; }
    prompts_.afterScene();
    objective(true);
    report(task_.dance()?"go_sound":"go_extra");
}

bool Controller::appointment(bool ready,bool phoneFree) {
    if (task_.phase==Phase::Cancel) {
        drain();
        if (!draining_) endAppointment(false);
        return true;
    }
    const auto* state=journal_.profession();
    if (!task_.active()) {
        const bool pending=ready && state && state->pendingTask()!=JobTask::None &&
            journal_.options() && !journal_.pending() && !draining_;
        // The job record stores the next service, never an active visit. A save made
        // in the room must not spawn a second guest or resume in street wear.
        if (pending && meeting::Appointment::recovery(state->pendingTask(),client_.idle(),
                !meeting_.guest()) && boothExit()) return true;
        const bool upstairs=pending && !save_.recovering() && meeting_.playerInSound(world_);
        if (upstairs && !meetingBlocked_)
            report(state->pendingTask()==JobTask::AuditionPrivate?"trial_location":
                   state->pendingTask()==JobTask::AuditionExtra?"trial_continue":"review_location");
        meetingBlocked_=upstairs;
        return false;
    }
    if (!ready || !task_.current(world_) || !state || !journal_.options() ||
        (cfg_.blockWithJason && world_.jasonInside) ||
        (task_.phase!=Phase::Finish && task_.phase!=Phase::Payment &&
         state->pendingTask()!=task_.task)) {
        endAppointment(true);
        return true;
    }
    if (task_.phase==Phase::Changing) {
        // Same tick path as a shift. No greeting, room preparation or
        // guest request until the selected outfit has been read back.
        clothes();
        return true;
    }
    if (task_.returning()) {
        // RELEASE must be polled to its own terminal even if the phone is
        // temporarily unavailable. Dialogue still requires a closed phone.
        appointmentReturn(phoneFree);
        return true;
    }
    // A closing seated ticket is still owned by AE. Poll before interpreting
    // a missing phone reading or the end of a clip as a cancelled visit.
    if (task_.phase==Phase::Scene && task_.dance()) {
        appointmentScene(phoneFree);
        return true;
    }
    if (!phoneFree) {
        prompts_.afterScene();
        if (task_.phase==Phase::Walk && meeting::eligible(world_,cfg_)) return true;
        endAppointment(true,"meet_locked");
        return true;
    }
    if (task_.phase==Phase::Scene) {
        appointmentScene(true);
        return true;
    }
    if (!meeting::eligible(world_,cfg_)) {
        endAppointment(true);
        return true;
    }
    if (task_.atDesk() || task_.phase==Phase::Walk) {
        if (task_.atDesk() && !task_.atCounter(club_.receptionPost(world_,task_.staff))) {
            endAppointment(true,"meet_desk");
            return true;
        }
        if (task_.phase==Phase::ReviewChoice) { counter(); return true; }
        if (task_.phase==Phase::Reception) {
            const auto outfit=closet_.check(client_,world_.player);
            if (outfit!=Dress::Dressed) {
                if (!task_.pause(technicalDt_,meeting::streamMs)) endAppointment(true,"meet_outfit_failed");
                return true;
            }
            task_.waiting=0;
        }
        const auto result=meeting_.tick(club_,world_,cfg_,true,technicalNow_);
        if (result==MeetingState::Blocked || result==MeetingState::Idle) {
            endAppointment(true,"meet_pair");
            return true;
        }
        if (task_.atDesk()) { counter(); return true; }
        if (result!=MeetingState::Ready) {
            if (club_.atReception(world_,task_.staff)) {
                if (prompts_.target(text_("stop_meeting"),technicalDt_)) endAppointment(false);
            } else prompts_.clear();
            if (meeting_.playerInSound(world_)) {
                if (!task_.pause(technicalDt_,meeting::streamMs)) endAppointment(true,"meet_pair");
            } else task_.waiting=0;
            return true;
        }
        task_.waiting=0;
        if (!prompts_.target(text_("meet_boobie"),technicalDt_,meeting_.guest())) return true;
        prompts_.afterScene();
        if (!task_.arrive(meeting_.valid(club_,world_,cfg_))) { endAppointment(true,"meet_pair"); return true; }
        objective(false);
    }
    if (!meeting_.valid(club_,world_,cfg_)) {
        endAppointment(true,"meet_pair");
        return true;
    }
    if (task_.phase==Phase::Arrival && !task_.spoken) {
        if (closet_.check(client_,world_.player)!=Dress::Dressed) {
            if (!task_.pause(technicalDt_,meeting::streamMs)) endAppointment(true,"meet_outfit_failed");
            return true;
        }
        task_.waiting=0;
    }
    if (task_.phase==Phase::Prepare) {
        appointmentStart();
    } else if (task_.phase==Phase::Payment) {
        const auto note=receipt_.note;
        appointmentPaid(note,receipt_.check(job_,svc_.wallet.read(),technicalDt_));
    } else if (task_.phase==Phase::Consent) {
        const bool off=!journal_.options()->offers(task_.kind());
        const auto label=task_.dance()?(off?"once_dance":"task_dance"):(off?"once_extra":"task_extra");
        const auto answer=prompts_.choices({{1,text_(label)},{2,text_("cancel")}},true);
        if (answer==2 || prompts_.failed()) endAppointment(false);
        else if (answer==1) {
            prompts_.afterScene();
            task_.phase=Phase::Prepare;
            task_.waiting=0;
        }
    } else appointmentScript();
    return true;
}

void Controller::appointmentScript() {
    if (task_.wait>dt_) { task_.wait-=dt_; return; }
    const bool finish=task_.phase==Phase::Finish;
    if (task_.spoken==4) {
        if (finish) {
            meeting_.depart(generation_);
            endAppointment(false);
        }
        else {
            task_.phase=Phase::Consent;
            prompts_.afterScene();
            const auto key=task_.dance()?"lap_consent":
                task_.task==JobTask::AuditionExtra?"extra_consent":"review_consent";
            svc_.notice(VISE_GAMEUI_NOTICE_TIP,"",text_(key),6.f);
        }
        return;
    }
    const auto phase=finish?".finish.":task_.task==JobTask::AuditionExtra?".extra.":".arrive.";
    const auto key=group(task_.task)+phase+std::to_string(++task_.spoken);
    const bool player=(task_.spoken%2)==unsigned(finish);
    const auto line=text_(player?"player":"name")+": "+text_(key);
    task_.wait=meeting::speechMs(line);
    svc_.say(line,static_cast<int>(task_.wait));
}

void Controller::appointmentDress(Dress result) {
    if (result==Dress::Pending) return;
    if (result!=Dress::Dressed || !task_.dressed(save_)) {
        auto reason=result==Dress::SaveFailed?"save_error":result==Dress::NotReady?"meet_not_ready":"meet_outfit_failed";
        if (result==Dress::Incomplete) {
            switch (closet_.missing()) {
            case wardrobe::Top: reason="meet_top"; break;
            case wardrobe::Bottom: reason="meet_bottom"; break;
            case wardrobe::Shoes: reason="meet_shoes"; break;
            case wardrobe::Layer: reason="meet_layer"; break;
            default: reason="meet_incomplete"; break;
            }
        }
        report(reason);
        endAppointment(false);
        return;
    }
    rack_.worn(closet_.look());
    svc_.rememberLook(generation_,closet_.look().top);
    prompts_.afterScene();
}

void Controller::appointmentStart() {
    const auto actor=meeting_.guest();
    const auto kind=task_.kind();
    // The desk is the sole writer of the uniform. Verify again after the
    // player has walked upstairs, without acquiring, moving or freezing either ped.
    const auto dress=closet_.check(client_,world_.player);
    if (!task_.uniform) { endAppointment(true,"meet_outfit_failed"); return; }
    if (!nativeExists(n::ENTITY::_IS_ENTITY_FROZEN)) { endAppointment(true,"meet_locked"); return; }
    if (!client_.idle() || dress!=Dress::Dressed ||
        invoke<bool>(n::ENTITY::_IS_ENTITY_FROZEN,ped(actor)) ||
        invoke<bool>(n::ENTITY::_IS_ENTITY_FROZEN,ped(world_.player))) {
        if (!task_.pause(technicalDt_,meeting::streamMs))
            endAppointment(true,dress!=Dress::Dressed?"meet_outfit_failed":"meet_locked");
        return;
    }
    const bool trial=task_.dance() || task_.task==JobTask::AuditionExtra;
    const u32 amount=task_.dance()?0u:trial?1125u:10000u;
    const auto balance=svc_.wallet.read();
    if (balance<0 || balance>999999999LL-amount) {
        report(balance<0?"no_payment":"wallet_full");
        endAppointment(false);
        return;
    }
    const auto people=task_.dance()?club_.candidates(world_):provider::Census{};
    const provider::Offer offer(Meeting::site(),kind,world_.player,actor,pose(world_.player),people,
                                 task_.dance()?cfg_.privateMs:0);
    if (!offer.valid() || !meeting_.valid(club_,world_,cfg_) ||
        !job_.openMission(world_,actor,amount)) { endAppointment(true,"meet_pair"); return; }
    const auto request=offer.request();
    const auto language=text_.portuguese()?AE_LANG_PT:AE_LANG_EN;
    if (task_.dance()) task_.trip.origin=position(actor);
    arrival_.capture(kind,world_,actor);
    const auto rc=client_.start(request,language,trial?AE_WI_TRIAL:AE_WI_REVIEW);
    if (task_.dance() && rc==AE2_OK) {
        trial_={};
        trial_.active=true;
        trial_.start=gameTime_;
    }
    if (rc!=AE2_OK || !job_.begin(kind,actor)) {
        if (cfg_.diagnostics) log("Meeting request refused, result="+std::to_string(rc));
        endAppointment(true,"meet_locked");
        return;
    }
    permitted_.clear();
    if (request.occupantCount)
        permitted_.assign(request.occupants,request.occupants+request.occupantCount);
    surveyPlace_=spaceProbeMs_=task_.waiting=0;
    task_.phase=Phase::Scene;
    sceneWait_=0;
}

void Controller::appointmentReturn(bool phoneFree) {
    auto& trip=task_.trip;
    if (task_.phase==Phase::Return) {
        const auto sample=client_.observe();
        if (sample) trial_.sample(*sample);
        const auto result=sample && sample->status.activeMs==trip.heldMs
                                 ? provider::released(*sample,trip.placeId,trip.closing)
                                 : provider::ReturnStatus::Refused;
        if (result==provider::ReturnStatus::Refused) {
            const auto reason=sample?sample->status.reason:AE_NONE;
            if (sample && sample->terminal())
                trial_.last=meeting_.returning(world_,cfg_,trip.seat(),permitted_);
            endAppointment(true,reason==AE_ACTOR_LOST?"meet_return_guest":
                                reason==AE_RESTORE_FAILED?"meet_return":"meet_release");
            return;
        }
        if (result==provider::ReturnStatus::Waiting) {
            // RELEASE may leave both people in the booth, then move one at
            // a time. Charge the same return budget without testing arrival.
            trial_.last=meeting_.retained(world_,cfg_);
            if (!trip.observe(trial_.last,technicalDt_,technical::returnMs))
                endAppointment(true,trial_.last.valid()?"meet_release":"meet_return_guest");
            return;
        }
        trip.unverified=result==provider::ReturnStatus::Unverified;
        task_.phase=Phase::Rejoin;
    }
    const auto current=meeting_.returning(world_,cfg_,trip.seat(),permitted_);
    trial_.last=current;
    const bool released=task_.phase==Phase::Rejoin && client_.idle();
    const bool check=released && phoneFree && (current.together() || trip.mayMove(current));
    const bool present=check && current.together() && meeting_.reunited(club_,world_,cfg_);
    const bool dressed=check && closet_.check(client_,world_.player)==Dress::Dressed;
    trial_.outfit=check?(dressed?2:1):0;
    if (!trip.observe(current,technicalDt_,technical::returnMs)) {
        const auto reason=!current.valid()?"meet_return_guest":!released?"meet_release":
            current.guest==meeting::Leg::Missing?"meet_return_guest":
            !phoneFree?"meet_locked":check && !dressed?"meet_return_outfit":
            !current.together()?"meet_return_room":"meet_return_guest";
        endAppointment(true,reason);
        return;
    }
    if (!released || !phoneFree || !dressed) return;
    const auto latest=svc_.load();
    if (!latest.known || latest.generation!=generation_ || latest.save!=save_) {
        endAppointment(true,"save_error");
        return;
    }
    if (trip.mayMove(current)) {
        meeting_.bringBack(club_,world_,cfg_,trip,permitted_);
        return;
    }
    if (!task_.canRecord(current,phoneFree,present,dressed)) return;
    // Even AE_CANCELLED needs current evidence for both people and the
    // outfit. A recorded lap is not a payment or consent to start Extra.
    if (!journal_.finishTask(task_.task)) { endAppointment(true,"save_error"); return; }
    task_.task=JobTask::AuditionExtra;
    job_.close();
    if (!journal_.beginTask(task_.task)) { endAppointment(true,"resume_extra"); return; }
    trial_.finish(trip.moved?"recovered":trip.unverified?"late":"rejoined","extra");
    permitted_.clear();
    prompts_.afterScene();
    task_.nextStep();
}

void Controller::appointmentScene(bool phoneFree) {
    auto sample=client_.observe();
    if (!sample) { endAppointment(true,"meet_locked"); return; }
    const auto& s=sample->status;
    trial_.sample(*sample);
    if (cfg_.diagnostics && !trial_.active && (lastDiagnostic_.ticket!=s.ticket || lastDiagnostic_.stage!=s.stage ||
        lastDiagnostic_.reason!=s.reason || lastDiagnostic_.placeId!=s.placeId)) {
        log("Meeting stage="+std::to_string(s.stage)+" reason="+std::to_string(s.reason)+
            " place="+std::to_string(s.placeId)+" permitted="+std::to_string(permitted_.size()));
        lastDiagnostic_=s;
    }
    if (s.stage==AE_INTERRUPTED) {
        endAppointment(true,s.reason==AE_OCCUPIED?(task_.dance()?"meet_occupied":"meeting_busy"):
                            s.reason==AE_RESTORE_FAILED?"meet_return":s.reason==AE_ACTOR_LOST?"meet_pair":
                            s.reason==AE_WORLD_BLOCKED?"meet_locked":"");
        return;
    }
    auto& trip=task_.trip;
    if (task_.dance() && (s.stage==AE_CLOSING || s.stage==AE_HELD || trip.windingDown)) {
        // This is the *first* closing, before a voluntary hold. There is
        // no permission to release, move, change clothes or start Extra yet.
        const auto seat=s.placeId&255;
        const auto expected=(u32(Meeting::site().id)<<16)|(u32(AE_SEATED)<<8)|seat;
        if ((s.stage!=AE_CLOSING && s.stage!=AE_HELD) || !seat || s.placeId!=expected ||
            (trip.placeId && s.placeId!=trip.placeId) ||
            (trip.heldSlice && (s.stage!=AE_HELD || sample->elapsed))) {
            endAppointment(true,"meet_release");
            return;
        }
        trip.windingDown=true;
        trip.placeId=s.placeId;
        const auto frame=meeting_.retained(world_,cfg_);
        trial_.last=frame;
        if (!frame.valid()) { endAppointment(true,"meet_pair"); return; }
        if (s.stage==AE_HELD) {
            if (!sample->voluntary()) { endAppointment(true,"meet_release"); return; }
            if (!trip.heldSlice) trip.heldSlice=sample->elapsed;
            sample->elapsed=*trip.heldSlice;
        }
        // HELD still belongs to the seated service. Use the live booth,
        // binding and accepted occupants below, as during playback.
        if (s.stage==AE_CLOSING || !phoneFree || frame.player==meeting::Leg::Missing ||
            frame.guest==meeting::Leg::Missing) {
            if (!task_.pause(technicalDt_,technical::returnMs)) endAppointment(true,"meet_pair");
            return;
        }
    }
    if (!phoneFree) { endAppointment(true,"meet_locked"); return; }
    // Refresh at the destination before checking its occupants. Only a
    // census that AE accepted belongs to this ticket. The sound room never
    // yields occupants, even on a leg returning from an occupied booth.
    if (task_.dance() && world_.inside && world_.venue==Venue::Hearts &&
        (s.stage==AE_STARTING || s.stage==AE_PLAYING || s.stage==AE_HELD)) {
        if (s.stage==AE_STARTING) spaceProbeMs_=0;
        if (!updateOccupants(Activity::Private,meeting_.guest(),s)) {
            endAppointment(true,"meet_locked");
            return;
        }
    }
    const auto arrival=arrival_.observe(s,world_,meeting_.guest(),Meeting::site(),task_.kind(),technicalNow_);
    if (arrival==Arrival::Result::Reject) { endAppointment(true,"meet_pair"); return; }
    if (arrival==Arrival::Result::Wait) {
        const u32 seat=task_.dance()?(s.placeId&255u):0u;
        sceneWait_=technical::advance(sceneWait_,technicalDt_,technical::sceneMs);
        if (sceneWait_>=technical::sceneMs ||
            !meeting_.awaitingArrival(club_,world_,cfg_,seat,permitted_))
            endAppointment(true,"meet_pair");
        return;
    }
    const bool there=s.stage==AE_PLAYING || s.stage==AE_HELD;
    if (!meeting_.valid(club_,world_,cfg_,task_.kind(),there,
            there?std::optional<u32>(s.placeId):std::nullopt,permitted_)) {
        // observe() has renewed this same lease. Discard this interval,
        // never permit credit, a step or another request on missing data.
        if (task_.dance() && (s.stage==AE_HELD || ((s.stage==AE_STARTING || s.stage==AE_PLAYING) &&
            meeting_.transferring(club_,world_,cfg_,permitted_))) && task_.pause(technicalDt_,technical::returnMs)) return;
        endAppointment(true,"meet_pair");
        return;
    }
    task_.waiting=0;
    if (task_.dance() && s.stage==AE_PLAYING && sample->confirmed()) {
        if (trip.placeId && trip.placeId!=s.placeId) { endAppointment(true,"meet_pair"); return; }
        trip.placeId=s.placeId;
    }
    if (s.stage==AE_PLAYING && sample->confirmed()) sceneWait_=0;
    else if (!sample->terminal() && s.stage!=AE_HELD) {
        sceneWait_=technical::advance(sceneWait_,technicalDt_,technical::sceneMs);
        if (sceneWait_>=technical::sceneMs) endAppointment(true);
        return;
    }
    // The mission clock never enters the shift, daily allowances or tips.
    provider::accrue(job_,*sample,[](Credit){},[](Person){});
    const bool playing=s.stage==AE_PLAYING && sample->confirmed() && (s.signals&AE_FOCUSED);
    if (playing && task_.dance()) lapClock(meeting::secondsLeft(cfg_.privateMs,job_.run().activeMs));
    if (task_.compliment(playing)) {
        const auto line=text_("name")+": "+text_("trial.uniform");
        task_.wait=meeting::speechMs(line);
        svc_.say(line,static_cast<int>(task_.wait));
    } else if (task_.wait>dt_) task_.wait-=dt_;
    else {
        task_.wait=0;
        const auto cue=task_.guide.cue(task_.kind(),playing,job_.durationReached());
        if (!cue.empty()) svc_.say(text_(cue),6500);
    }
    // Same lap sequence and mid-point as a regular customer. Preserve a
    // prior manual step and keep the complete uniform on for the return.
    if (playing && task_.dance() && !task_.advanced && job_.run().activeMs>=cfg_.privateMs/2)
        task_.advanced=s.changes || s.step || client_.command(AE_NEXT);
    if (!sample->terminal() && s.stage!=AE_HELD) return;
    const auto stop=provider::classify(job_,*sample,false);
    const bool reached=job_.durationReached();
    const auto settled=job_.finish(job_.run().token,stop);
    if (!settled.completed) {
        if (trial_.active) trial_.cause=reached?"unconfirmed":"short";
        endAppointment(true);
        return;
    }
    if (task_.dance()) {
        if (!client_.held()) { endAppointment(true); return; }
        task_.trip.placeId=s.placeId; // already matched to the actual booth
        task_.trip.heldMs=s.activeMs;
        task_.phase=Phase::Return;
        const bool accepted=client_.command(AE_RELEASE);
        trial_.release=accepted?2:1;
        if (!accepted) { endAppointment(true,"meet_release"); return; }
        return;
    }
    const auto current=svc_.load();
    if (!settled.credit || !settled.credit.mission || !current.known || current.generation!=generation_ ||
        current.save!=save_ || !meeting_.valid(club_,world_,cfg_) || !journal_.finishTask(task_.task)) {
        endAppointment(true);
        return;
    }
    // A durable consumption precedes the only wallet operation. An ambiguous
    // transaction can be reported, never replayed by a reload or another tick.
    task_.phase=Phase::Payment;
    appointmentPaid(settled.credit,pay(job_,settled.credit,svc_.wallet,&receipt_));
}

void Controller::appointmentPaid(Credit money,Payment state) {
    if (state==Payment::Pending) return;
    const bool confirmed=state==Payment::Confirmed;
    const bool recorded=journal_.settleTask(task_.task,confirmed);
    paymentNotice(money,state);
    if (!confirmed || !recorded) {
        if (!recorded) report("save_error");
        endAppointment(false);
        return;
    }
    job_.close();
    task_.phase=Phase::Finish;
    task_.wait=task_.spoken=0;
}
}
