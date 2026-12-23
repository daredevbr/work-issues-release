#include "host/Controller.hpp"

namespace wi::host {
namespace {
enum Choice { Wait, Hug, Kiss, Private, Flirt, Extra, Back, Pole, Group, Guest };
}
bool Controller::guestOk(Person who,float range) const {
    return club_.customer(world_,who,cfg_.menOnly,range);
}
void Controller::idle() {
    if (scan_<=dt_) {
        cast_=club_.find(world_,cfg_,recent_);
        scan_=230;
    } else scan_-=dt_;
    // An attendant can despawn or change tasks mid-conversation. The service
    // remains available at the staffed counter for the entire wardrobe swap.
    if (atDesk()) {
        if (prompts_.target(text_(job_.onDuty()?"clockout":club_.site().deskKey),dt_)) desk();
        return;
    }
    if (!job_.onDuty()) { prompts_.clear(); return; }
    bool guest=cast_.guest && cast_.guest!=recent_ && guestOk(cast_.guest,2.4f);
    bool pole=cast_.pole;
    bool group=cast_.dancer && club_.performer(world_,cast_.dancer);
    // All simultaneously available actions remain reachable at a crowded stage.
    int choice=Wait;
    if (pole && group && guest)
        choice=prompts_.choices({{Pole,text_("pole")},{Group,text_("group")},{Guest,text_("approach")}});
    else if (pole && group)
        choice=prompts_.choices({{Pole,text_("pole")},{Group,text_("group")}});
    else if (pole && guest)
        choice=prompts_.choices({{Pole,text_("pole")},{Guest,text_("approach")}});
    else if (group && guest)
        choice=prompts_.choices({{Group,text_("group")},{Guest,text_("approach")}});
    else if (guest) { if (prompts_.target(text_("approach"),dt_,cast_.guest)) choice=Guest; }
    else if (group) { if (prompts_.target(text_("group"),dt_,cast_.dancer)) choice=Group; }
    else if (pole) { if (prompts_.target(text_("pole"),dt_)) choice=Pole; }
    else prompts_.clear();

    switch (choice) {
    case Guest:
        chat_={Talk::Menu,cast_.guest};
        line("approach");
        quiet_=350;
        break;
    case Pole:
        start(Activity::Pole);
        break;
    case Group:
        if (club_.performer(world_,cast_.dancer)) {
            dancer_=cast_.dancer;
            line("invite_group");
            start(Activity::Group);
        }
        break;
    default: break;
    }
}
void Controller::offer(Activity kind) {
    if (!journal_.offers(kind) || (kind==Activity::Extra && !job_.extraAvailable(chat_.partner))) {
        if (job_.vip()) leaveBooth();
        else clearTalk();
        return;
    }
    chat_.phase=Talk::Asking;
    chat_.elapsed=0;
    chat_.offer=kind;
    chat_.yes=job_.accepts();
    line("ask_"+std::string(name(kind)),2600);
    if (cfg_.diagnostics) log("Offer "+std::string(name(kind)));
}
void Controller::leaveBooth() {
    job_.leaveBooth();
    if (client_.ticket()) cancelTicket(world_.inside && !world_.danger && world_.freeRoam);
    recoat_=4500;
    clearTalk();
}
void Controller::talk() {
    const auto other=chat_.partner;
    if (!guestOk(other)) {
        if (job_.vip()) leaveBooth();
        else clearTalk();
        report("empty");
        return;
    }
    chat_.elapsed+=dt_;
    if (chat_.elapsed>=30000 || prompts_.failed()) {
        if (job_.vip()) leaveBooth();
        else clearTalk();
        return;
    }
    const auto privateLine=text_.amount("private",cfg_.privateFee);
    const auto extraLine=text_.amount("extras",cfg_.extraFee);
    int answer=Wait;
    switch (chat_.phase) {
    case Talk::Menu: {
        // Keep visible actions contiguous. The prompt maps its last item
        // to B even when the two optional offers are both disabled.
        const bool dance=journal_.offers(Activity::Private);
        const bool extra=journal_.offers(Activity::Extra) && job_.extraAvailable(other);
        const Option flirt{Flirt,text_("romance")},back{Back,text_(job_.vip()?"leave":"back")};
        if (dance && extra)
            answer=prompts_.choices({flirt,{Private,privateLine},{Extra,extraLine},back},true);
        else if (dance) answer=prompts_.choices({flirt,{Private,privateLine},back},true);
        else if (extra) answer=prompts_.choices({flirt,{Extra,extraLine},back},true);
        else answer=prompts_.choices({flirt,back},true);
        break;
    }
    case Talk::Flirt:
        answer=prompts_.choices({{Hug,text_("hug")},{Kiss,text_("kiss")},{Back,text_("back")}},true);
        break;
    case Talk::Asking:
        if (chat_.elapsed>=2650) {
            line(chat_.yes?"yes":"no",2000);
            chat_.elapsed=0;
            chat_.phase=Talk::Answering;
        }
        return;
    case Talk::Answering:
        if (chat_.elapsed<1800) return;
        if (!chat_.yes) {
            recent_=other;
            recentMs_=cfg_.offerPauseMs;
            if (job_.vip()) leaveBooth();
            else clearTalk();
            return;
        }
        start(chat_.offer,other);
        return;
    default: clearTalk(); return;
    }
    switch (answer) {
    case Hug: offer(Activity::Hug); break;
    case Kiss: offer(Activity::Kiss); break;
    case Private: offer(Activity::Private); break;
    case Extra: offer(Activity::Extra); break;
    case Flirt: chat_={Talk::Flirt,other}; quiet_=300; break;
    case Back:
        if (chat_.phase==Talk::Flirt) { chat_={Talk::Menu,other}; quiet_=300; }
        else if (job_.vip()) leaveBooth();
        else clearTalk();
        break;
    default: break;
    }
}
}
