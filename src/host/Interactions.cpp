#include "host/Controller.hpp"

namespace wi::host {
namespace {
enum Choice { Wait, Hug, Kiss, Private, Flirt, Extra, Back, Pole, Group, Guest, Pair, Converse, More };
constexpr u32 lineMs=3200;
}
bool Controller::guestOk(Person who,float range) const {
    return club_.customer(world_,who,cfg_.menOnly,range);
}
std::optional<club::DanceSpot> Controller::pairSpot(Person who,bool acquired) const {
    if (!client_.supportsPair() || !job_.onDuty() || job_.vip() ||
        (!acquired && !client_.idle())) return {};
    return club_.pairSpot(world_,who,cfg_.menOnly,floors_,acquired);
}
void Controller::idle() {
    if (scan_<=technicalDt_) {
        cast_=club_.find(world_,cfg_,recent_);
        scan_=230;
    } else scan_-=technicalDt_;
    // An attendant can despawn or change tasks mid-conversation. The service
    // remains available at the staffed counter for the entire wardrobe swap.
    if (atDesk()) {
        auto key=job_.onDuty()?std::string_view("clockout"):club_.site().deskKey;
        if (const auto* state=journal_.profession(); state && !job_.onDuty()) {
            switch (state->reception(world_.venue)) {
            case Reception::Request: key="request_meeting"; break;
            case Reception::Directions: key="go_to_jack"; break;
            case Reception::Dance:
            case Reception::Extra: key=world_.venue==Venue::Hearts?"find_boobie":"go_to_jack"; break;
            case Reception::Review: key="desk_review"; break;
            case Reception::Shift: break;
            }
        }
        if (prompts_.target(text_(key),technicalDt_)) desk();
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
    else if (guest) { if (prompts_.target(text_("approach"),technicalDt_,cast_.guest)) choice=Guest; }
    else if (group) { if (prompts_.target(text_("group"),technicalDt_,cast_.dancer)) choice=Group; }
    else if (pole) { if (prompts_.target(text_("pole"),technicalDt_)) choice=Pole; }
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
    chat_.yes=job_.accepts(kind,chat_.partner);
    line("ask_"+std::string(name(kind)),2600);
    if (cfg_.diagnostics) log("Offer "+std::string(name(kind)));
}
void Controller::leaveBooth() {
    job_.leaveBooth();
    if (client_.ticket()) cancelTicket(world_.inside && !world_.danger && world_.freeRoam);
    recoat_=technical::recoatMs;
    recoatSubmitted_=false;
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
    if (chat_.offer==Activity::Pair) {
        const auto spot=pairSpot(other);
        if (!spot || spot->floor.index!=chat_.floorIndex) {
            clearTalk();
            report("unavailable");
            return;
        }
    }
    chat_.elapsed+=dt_;
    if (chat_.elapsed>=30000 || prompts_.failed()) {
        if (job_.vip()) leaveBooth();
        else clearTalk();
        return;
    }
    int answer=Wait;
    switch (chat_.phase) {
    case Talk::Menu: {
        // Keep visible actions contiguous. The prompt maps its last item
        // to B even when the two optional offers are both disabled.
        const bool dance=journal_.offers(Activity::Private);
        const bool extra=journal_.offers(Activity::Extra) && job_.extraAvailable(other);
        const auto dancePrice=privateQuote(), extraPrice=extraQuote();
        const auto privateLine=text_.amount("private",dancePrice);
        const auto extraLine=text_.amount("extras",extraPrice);
        const Option flirt{Flirt,text_("romance")},back{Back,text_(job_.vip()?"leave":"back")};
        if (dance && extra)
            answer=prompts_.choices({flirt,{Private,privateLine},{Extra,extraLine},back},true);
        else if (dance) answer=prompts_.choices({flirt,{Private,privateLine},back},true);
        else if (extra) answer=prompts_.choices({flirt,{Extra,extraLine},back},true);
        else answer=prompts_.choices({flirt,back},true);
        // Freeze exactly the amount on the selected row until this offer ends.
        if (answer==Private || answer==Extra) chat_.quote=answer==Private ? dancePrice : extraPrice;
        break;
    }
    case Talk::Flirt:
    case Talk::MoreFlirt: {
        const auto spot=pairSpot(other);
        const u32 index=spot?spot->floor.index:0;
        if (chat_.floorIndex!=index) prompts_.clear();
        chat_.floorIndex=index;
        const Option hug{Hug,text_("hug")},kiss{Kiss,text_("kiss")},back{Back,text_("back")};
        const Option converse{Converse,text_("talk")};
        if (chat_.phase==Talk::MoreFlirt) {
            if (spot) answer=prompts_.choices({converse,{Pair,text_("pair")},back},true);
            else answer=prompts_.choices({converse,back},true);
        } else if (spot) answer=prompts_.choices({hug,kiss,{More,text_("more_flirt")},back},true);
        else answer=prompts_.choices({hug,kiss,converse,back},true);
        break;
    }
    case Talk::Talking: {
        // Keep the same guest and exchange until the fourth line has finished.
        if (prompts_.choices({{Back,text_("back")}},true)==Back) {
            chat_={Talk::Flirt,other};
            quiet_=300;
            return;
        }
        if (prompts_.failed() || (chat_.spoken && chat_.elapsed<lineMs)) return;
        if (chat_.spoken==4) {
            job_.talked(other);
            prompts_.afterScene();
            chat_={Talk::Menu,other};
            quiet_=300;
            return;
        }
        ++chat_.spoken;
        chat_.elapsed=0;
        const auto key="flirt.talk."+std::to_string(chat_.dialogue)+"."+std::to_string(chat_.spoken);
        const auto& words=text_(key);
        svc_.say(chat_.spoken%2 ? text_("player")+": "+words : words,lineMs);
        return;
    }
    case Talk::Asking:
        if (chat_.elapsed>=2650) {
            // A canceled invitation or a provider failure is not a refusal.
            if (!chat_.yes) job_.declined(other);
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
    case Pair: offer(Activity::Pair); break;
    case Private: offer(Activity::Private); break;
    case Extra: offer(Activity::Extra); break;
    case Flirt: chat_={Talk::Flirt,other}; quiet_=300; break;
    case More: chat_={Talk::MoreFlirt,other}; quiet_=300; break;
    case Converse:
        chat_={Talk::Talking,other};
        chat_.dialogue=std::uniform_int_distribution<u32>(1,8)(dialogue_);
        prompts_.afterScene();
        break;
    case Back:
        if (chat_.phase==Talk::MoreFlirt) { chat_={Talk::Flirt,other}; quiet_=300; }
        else if (chat_.phase==Talk::Flirt) { chat_={Talk::Menu,other}; quiet_=300; }
        else if (job_.vip()) leaveBooth();
        else clearTalk();
        break;
    default: break;
    }
}
}
