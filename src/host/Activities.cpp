#include "host/Controller.hpp"
#include "provider/Receipt.hpp"

namespace wi::host {
void Controller::start(Activity kind,Person customer) {
    if (!available() || !world_.eligible(cfg_) || !world_.openForWork() ||
        !job_.onDuty() || job_.busy() || job_.venue()!=world_.venue || !journal_.offers(kind) ||
        (kind==Activity::Extra && !job_.extraAvailable(customer)) ||
        (needsCustomer(kind) && !guestOk(customer)) ||
        (kind==Activity::Group && !club_.performer(world_,dancer_)) ||
        !closet_.verify(client_,world_.player) || (customer && !club_.keep(customer))) {
        if (job_.vip()) leaveBooth();
        else clearTalk();
        report("unavailable");
        return;
    }

    Pose origin=pose(world_.player);
    if (kind==Activity::Group) origin.yaw=pose(dancer_).yaw;
    const bool census=kind==Activity::Pole || kind==Activity::Private;
    const provider::Offer offer(club_.site(),kind,world_.player,customer,origin,
        census ? club_.candidates(world_) : provider::Census{},cfg_.privateMs);
    const auto language=text_.portuguese()?AE_LANG_PT:AE_LANG_EN;
    const auto rc=offer.valid() ? client_.start(offer.request(),language) : AE2_UNAVAILABLE;
    if (rc!=AE2_OK) {
        // A denied request cannot consume an existing reservation.
        if (cfg_.diagnostics) log("Request rejected, result="+std::to_string(rc));
        if (customer && (!job_.vip() || client_.held())) {
            chat_={Talk::Menu,customer};
            quiet_=300;
        } else if (job_.vip()) leaveBooth();
        else clearTalk();
        report(rc==AE2_BUSY?"not_ready":"unavailable");
        return;
    }
    const auto id=job_.begin(kind,customer);
    if (!id) {
        cancelTicket(true);
        job_.leaveBooth();
        clearTalk();
        return;
    }
    clearTalk();
    if (cfg_.diagnostics)
        log("Begin "+std::string(name(kind))+" #"+std::to_string(id)+" via Adult Enterprise");
    stopSent_=switched_=outerOff_=false;
    sceneWait_=layerWait_=0;
    surveyPlace_=spaceProbeMs_=0;
}

void Controller::updateOccupants(Activity kind,Person guest,const AeStatus& status) {
    if (kind!=Activity::Pole && kind!=Activity::Private) return;
    // The origin may stream a different population from the selected booth.
    // Refresh immediately on each move, even if the last list was empty.
    const bool moved=status.placeId!=surveyPlace_;
    if (!moved && spaceProbeMs_>dt_) { spaceProbeMs_-=dt_; return; }
    surveyPlace_=status.placeId;
    spaceProbeMs_=120;
    CrowdCounts counts{};
    const bool trace=cfg_.diagnostics && (moved || (status.stage==AE_STARTING && !status.activeMs));
    auto people=provider::permitted(kind,club_.candidates(world_,trace?&counts:nullptr),world_.player,guest);
    if (trace)
        log("Arrival place="+std::to_string(status.placeId)+" candidates="+std::to_string(counts.nearby)+
            " other="+std::to_string(counts.otherInterior)+" protected="+std::to_string(counts.protectedRole)+
            " unsafe="+std::to_string(counts.unsafe)+" allowed="+std::to_string(people.size()));
    if (!client_.occupants(people) && cfg_.diagnostics)
        log("Occupant list not accepted by the active session.");
}

bool Controller::maintainReservation() {
    if (!client_.held() || !guestOk(job_.vip())) return false;
    const auto sample=client_.observe();
    if (!sample || sample->status.stage!=AE_HELD || !sample->voluntary()) return false;
    updateOccupants(Activity::Private,job_.vip(),sample->status);
    return true;
}

void Controller::progress(const provider::Sample& sample) {
    provider::accrue(job_,sample,[this](Credit money){ credit(money); },
        [this](Person guest){ journal_.complete(Activity::Private,guest); });
}

void Controller::active() {
    const auto& session=job_.run();
    const auto issue=session.guest ? club_.customerIssue(world_,session.guest,cfg_.menOnly,4.f)
                                    : std::string_view{};
    if (!issue.empty() || (session.kind==Activity::Group && !club_.performer(world_,dancer_))) {
        if (cfg_.diagnostics) log("Activity lost participant: "+std::string(issue.empty()?"performer":issue));
        finish(Stop::Invalid);
        return;
    }
    const auto sample=client_.observe();
    if (!sample) {
        if (cfg_.diagnostics) log("Missing or inconsistent session receipt.");
        finish(Stop::Invalid);
        return;
    }
    const auto& s=sample->status;
    // Record transitions and coarse intervals only. Do not log actor handles.
    if (cfg_.diagnostics && (lastDiagnostic_.ticket!=s.ticket || lastDiagnostic_.stage!=s.stage ||
        lastDiagnostic_.changes!=s.changes || lastDiagnostic_.placeId!=s.placeId ||
        lastDiagnostic_.activeMs/2000!=s.activeMs/2000)) {
        log("AE session #"+std::to_string(session.token)+" stage="+std::to_string(s.stage)+
            " reason="+std::to_string(s.reason)+" signals="+std::to_string(s.signals)+
            " active_ms="+std::to_string(s.activeMs)+" place="+std::to_string(s.placeId)+
            " step="+std::to_string(s.step)+" changes="+std::to_string(s.changes));
        lastDiagnostic_=s;
    }
    if (sample->terminal() || s.stage==AE_HELD) {
        // Process the last confirmed interval, including a voluntary end
        // received before we ever observed the first frame.
        if (s.stage!=AE_INTERRUPTED && (sample->voluntary() ||
            (isSocial(session.kind) && stopSent_ && s.reason==AE_GESTURE_DONE)))
            progress(*sample);
        finish(provider::classify(job_,*sample,stopSent_));
        return;
    }
    if (s.stage!=AE_CLOSING) updateOccupants(session.kind,session.guest,s);
    if (s.stage!=AE_PLAYING || !sample->confirmed() || stopSent_) {
        sceneWait_+=dt_;
        if (sceneWait_>30000) finish(Stop::Invalid);
        return;
    }
    sceneWait_=0;
    progress(*sample);
    if (isSocial(session.kind) && job_.durationReached()) {
        stopSent_=client_.command(AE_COMPLETE_GESTURE);
        if (!stopSent_) finish(Stop::Invalid);
        return;
    }
    const bool halfway=session.kind==Activity::Private && session.activeMs>=cfg_.privateMs/2;
    if (session.kind==Activity::Pole || halfway) {
        if (!outerOff_) {
            outerOff_=closet_.verify(client_,world_.player,false);
            if (!outerOff_) {
                if (!layerWait_ || (layerWait_/300)!=(layerWait_+dt_)/300)
                    closet_.layer(client_,world_.player,false);
                layerWait_+=dt_;
                if (layerWait_>2500) finish(Stop::Invalid);
                return;
            }
        }
        // Preserve a manual choice. Let the provider decide how to transition.
        if (halfway && !switched_) {
            switched_=s.changes || s.step || client_.command(AE_NEXT);
        }
    }
}

void Controller::credit(Credit money) {
    if (!money) return;
    const auto current=svc_.load();
    if (!current.known || current.generation!=generation_ || current.save!=save_ ||
        !world_.openForWork() || !world_.eligible(cfg_) || identity(nat::playerPedId())!=job_.owner()) {
        job_.claim(money);
        report("save_error");
        return;
    }
    if (receipt_) verifyCredit(receipt_.remaining);
    paymentNotice(money,pay(job_,money,svc_.wallet,&receipt_));
}

void Controller::verifyCredit(u32 elapsed) {
    const auto money=receipt_.note;
    const auto result=receipt_.check(job_,svc_.wallet.read(),elapsed);
    if (result!=Payment::Pending) paymentNotice(money,result);
}

void Controller::paymentNotice(Credit money,Payment result) {
    if (cfg_.diagnostics || (result!=Payment::Confirmed && result!=Payment::Pending))
        log(std::string(name(money.reason))+" credit #"+std::to_string(money.serial)+
            " amount="+std::to_string(money.dollars)+" status="+std::to_string(int(result)));
    if (result==Payment::Confirmed) {
        journal_.deposit(money.dollars,money.gratuity);
        const auto title=money.gratuity==money.dollars ? text_("tip") :
            money.gratuity ? text_.amount("private_with_tip",money.gratuity) :
            text_(money.reason==Activity::Extra ? "extra_paid" : "private_paid");
        svc_.notice(VISE_GAMEUI_NOTICE_TOAST,title,text_.amount("money",money.dollars),3.f);
    } else if (result!=Payment::Duplicate && result!=Payment::Pending)
        report(result==Payment::Full?"wallet_full":"no_payment");
}

void Controller::finish(Stop reason) {
    if (!job_.busy()) return;
    const Session session=job_.run();
    clearTalk(); // retain the guest until the outcome has been consumed
    prompts_.afterScene();
    const Settlement receipt=job_.finish(session.token,reason);
    const bool held=receipt.completed && session.kind==Activity::Private && client_.held();
    if (client_.ticket() && !held) cancelTicket(world_.inside && world_.freeRoam && !world_.danger);
    if (cfg_.diagnostics)
        log("Finish #"+std::to_string(session.token)+" active_ms="+std::to_string(session.activeMs)+
            " completed="+std::to_string(receipt.completed)+" reserved="+std::to_string(held));
    credit(receipt.credit);
    if (receipt.completed && session.kind==Activity::Extra)
        journal_.complete(Activity::Extra,session.guest);
    if (session.kind==Activity::Pole || session.kind==Activity::Private || session.kind==Activity::Extra)
        recoat_=4500;
    if (held) { chat_={Talk::Menu,session.guest}; return; }
    job_.leaveBooth();
    if (session.guest && (receipt.completed || reason==Stop::Canceled || reason==Stop::Occupied))
        chat_={Talk::Menu,session.guest};
    if (!draining_) returnToFloor(world_.inside && !world_.danger);
    if (reason==Stop::Occupied) report(session.kind==Activity::Extra?"rooms_busy":"unavailable");
    else if (!receipt.completed) report("cancelled");
}

void Controller::returnToFloor(bool resume) {
    // AE owns all physical transitions. Only update the conversation here.
    if (resume && job_.onDuty() && chat_.phase==Talk::Menu && guestOk(chat_.partner)) {
        quiet_=300;
        return;
    }
    chat_={};
    club_.release();
}

void Controller::cancelTicket(bool bringBack) {
    if (!client_.ticket()) return;
    const auto operation=!bringBack ? AE_ABANDON : client_.held() ? AE_RELEASE : AE_CANCEL;
    client_.command(operation);
    if (!draining_) drainMs_=0;
    draining_=true;
    returnAfterDrain_=bringBack;
}

bool Controller::drain() {
    if (!draining_) return false;
    const auto sample=client_.observe();
    if (sample && !sample->terminal()) {
        drainMs_+=dt_;
        if (drainMs_<AE_LEASE_MS) return true;
        // Releasing the connection is the last resort. Never handle a
        // receipt as a fresh success after a local cancellation.
        client_.disconnect();
        if (cfg_.diagnostics) log("Scene release timed out. Session closed.");
    }
    draining_=false;
    drainMs_=0;
    prompts_.afterScene();
    returnToFloor(returnAfterDrain_ && world_.inside && world_.freeRoam && !world_.danger);
    return true;
}
}
