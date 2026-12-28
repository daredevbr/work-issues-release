#include "host/PhoneView.hpp"
#include "content/Messages.hpp"
#include <ae/onlygram.h>

namespace wi::host {
std::string phoneLabel(std::string_view text,size_t maxBytes) {
    if (text.size()<=maxBytes) return std::string(text);
    if (maxBytes<3) return {};
    size_t end=maxBytes-3;
    while (end && (static_cast<unsigned char>(text[end])&0xC0)==0x80) --end;
    return std::string(text.substr(0,end))+"…";
}
std::string PhoneView::language() const {
    if (save.language==Language::Portuguese) return "PT-BR";
    return save.language==Language::English?"EN":text("default");
}
std::string PhoneView::cash(u64 dollars) const {
    std::string n=std::to_string(dollars);
    for (size_t i=n.size();i>3;i-=3) n.insert(i-3,1,text.portuguese()?'.':',');
    return "$"+n;
}
std::string PhoneView::status(size_t index) const {
    const auto id=venues[index].id;
    if (!save.invited() || journal.access(id)==Access::StoryLocked) return text("club_story");
    if (journal.access(id)==Access::Closed) return text("club_closed");
    if (journal.access(id)!=Access::Open) return text("club_unknown");
    if (!journal.profession()) return text("data_error");
    if (!journal.profession()->qualified()) return text("trial_pending");
    return text(journal.workingAt(id)?"on_shift":"active_club");
}
std::string PhoneView::tier() const {
    const auto* p=journal.profession();
    if (!p) return text("data_error");
    constexpr std::string_view tiers[]={"amateur","beginner","professional","expert"};
    return text(tiers[(p->level()-1)/5]);
}
std::string PhoneView::task() const {
    const auto* p=journal.profession();
    if (!p) return text("data_error");
    if (journal.pending()) return text("data_pending");
    if (!save.invited()) return text("before_invite");
    if (p->paymentUncertain()) return text("no_payment");
    switch (p->pendingTask()) {
    case JobTask::AuditionPrivate: return text("trial_location");
    case JobTask::AuditionExtra: return text("trial_continue");
    case JobTask::Review6:
    case JobTask::Review11:
    case JobTask::Review16: return text("review_location");
    default: return p->exhausted()?text.exhausted(p->availableAt()):text(!p->qualified()?"trial_start":"start_here");
    }
}

PhonePage PhoneView::compose() const {
    PhonePage page;
    const auto& opts=journal.options();
    const auto* p=journal.profession();
    const auto level=p?text("level")+" "+std::to_string(p->level()):text("data_error");
    const auto& club=venues[nav.club()];
    const auto choice=[&](u32 id,const std::string& label,std::string detail={},u32 flags=0) {
        page.choices.push_back({id,flags,phoneLabel(label,192),phoneLabel(detail,192)});
    };
    const auto toggle=[&](u32 id,std::string_view key,bool on,bool available=true) {
        const bool editable=opts && available;
        choice(id,text(key),opts?text(on?"enabled":"disabled"):"–",
            editable?(on?AE_OG_MARKED:0):AE_OG_DISABLED);
    };
    bool cancel=false;
    switch (nav.screen()) {
    case Screen::Thread: {
        page.title=phoneLabel(text("name"),128);
        const u32 pages=journal.pages(save);
        page.subtitle=phoneLabel(text("private_chat")+"   "+std::to_string(nav.page()+1)+
                                " / "+std::to_string(std::max(pages,3u))+"   "+language(),192);
        if (nav.page()<3) {
            for (const auto& line:messages::beat(nav.page()))
                page.messages.push_back({line.self,text(line.key)});
        } else if (const auto part=journal.taskPage(nav.page())) {
            constexpr std::array<std::string_view,4> calls{"trial","review.6","review.11","review.16"};
            const std::string stem(calls.at(part->group));
            if (part->reply) page.messages.push_back({false,text(stem+".after.1")});
            else for (int i=1;i<=3;++i)
                page.messages.push_back({i==2,text(stem+".call."+std::to_string(i))});
        }
        page.hint=phoneLabel(text(nav.readLast(pages)?"open_qos":nav.page()+1<pages?"next":"writing"),96);
        if (nav.readLast(pages) && (!cfg.phoneTile || !opts || !opts->enabled(Preference::QoSShortcut)))
            page.body=text("open_via_chat");
        return page;
    }
    case Screen::Home:
        page.title=text("qos_home");
        page.subtitle="Lucia";
        if (!p || !save.invited() || !p->qualified() || p->pendingTask()!=JobTask::None ||
            p->paymentUncertain() || p->exhausted()) page.body=task();
        choice(10,text("stripper"),p?tier()+" · "+level:level);
        choice(20,text("settings"),text("settings_hint"));
        break;
    case Screen::Directory:
        page.title=text("stripper");
        if (p) {
            page.subtitle=level+" "+text("of_twenty")+" · "+tier();
            page.progress=p->progressPercent();
        }
        page.body=task();
        for (size_t i=0;i<venues.size();++i)
            choice(100+u32(i),std::string(venues[i].name),status(i));
        break;
    case Screen::Club: {
        page.title=std::string(club.name);
        page.subtitle=text("stripper")+" · "+tier();
        const auto add=[&](std::string_view key,const std::string& value){
            page.body+=text(key)+"   "+value+"\n";
        };
        if (p) {
            const auto& stats=p->history.clubs[nav.club()];
            if (opts) {
                add("fee",cash(journal.price(cfg,club.id,Activity::Private)));
                add("extra_fee",cash(journal.price(cfg,club.id,Activity::Extra)));
            } else page.body+=text("options_missing")+"\n";
            add("shifts",std::to_string(stats.shifts));
            add("clients",std::to_string(stats.clients));
            add("privates",std::to_string(stats.privateDances));
            add("extras_count",std::to_string(stats.extras));
            add("tips_earned",cash(stats.tips));
            add("total_earned",cash(stats.earned));
            if (journal.workingAt(club.id)) add("shift_live",cash(journal.earnings()));
            page.body+=status(nav.club());
            if (club.id==Venue::Hearts) page.body+="\n"+task();
            if (club.id==Venue::Delights && journal.access(club.id)==Access::StoryLocked)
                page.body+="\n"+text("delights_story");
        } else page.body=text("data_error");
        break;
    }
    case Screen::Preferences:
        page.title=text("settings");
        page.subtitle="Work Issues";
        page.body=text(!opts?"options_missing":!save.invited()?"shortcut_pending":
                       !cfg.phoneTile?"shortcut_config":"shortcut_help");
        toggle(301,"show_qos",!save.invited() || (cfg.phoneTile && opts &&
               opts->enabled(Preference::QoSShortcut)),save.invited() && cfg.phoneTile);
        choice(310,text("work_options"),text("work_hint"));
        choice(320,text("rates_editor"),text("pay_hint"));
        choice(330,text("reset_profession"),text("reset_hint"));
        choice(340,text("language"),language());
        break;
    case Screen::Services:
        page.title=text("work_options");
        page.subtitle=text("preferences");
        page.body=text(!opts?"options_missing":!cfg.directExtras?"extra_after":"offers_help");
        choice(311,text("clients"),opts?text(opts->menOnly(cfg)?"men":"all_guests"):"–",opts?0:AE_OG_DISABLED);
        toggle(302,"offer_private",opts && opts->offers(Activity::Private));
        toggle(304,"offer_extra",opts && opts->offers(Activity::Extra));
        break;
    case Screen::Pay:
        page.title=text("rates_editor");
        page.subtitle=text("base_rates");
        for (size_t i=0;i<venues.size();++i) {
            const auto fees=opts?opts->base(cfg,venues[i].id):Settings::Fees{};
            choice(400+u32(i),std::string(venues[i].name),opts?
                cash(fees.dance)+" / "+cash(fees.extra):"–",opts?0:AE_OG_DISABLED);
        }
        toggle(410,"floor_tips",opts && opts->groupTips(cfg));
        break;
    case Screen::Edit:
        page.title=std::string(club.name);
        page.subtitle=text("base_rates");
        page.body=text("rates_hint");
        choice(420,text("fee"),cash(nav.fees().dance));
        choice(421,text("extra_fee"),cash(nav.fees().extra));
        choice(422,text("save_rates"));
        cancel=true;
        break;
    case Screen::Digits:
        page.title=text(nav.field()?"extra_fee":"fee");
        page.subtitle=std::string(club.name);
        page.body=nav.value()?cash(nav.value()):text("enter_rate");
        for (u32 i=0;i<10;++i) choice(500+i,std::to_string(i));
        choice(510,text("erase_digit"));
        choice(511,text("confirm"),{},nav.value()?0:AE_OG_DISABLED);
        cancel=true;
        break;
    case Screen::Professions:
        page.title=text("reset_profession");
        page.subtitle=text("reset_hint");
        choice(600,text("stripper"),level);
        cancel=true;
        break;
    case Screen::Reset:
        page.title=text("reset_confirm");
        page.subtitle=text("stripper");
        page.body=text("reset_warning");
        choice(900,text("cancel"),{},AE_OG_BACK_ROW);
        choice(601,text("reset_profession"),{},!p || journal.working() || !save.invited() ||
               save.recovering() || journal.pending()?AE_OG_DISABLED:0);
        break;
    }
    if (nav.screen()!=Screen::Reset) choice(900,text(cancel?"cancel":"back"),{},AE_OG_BACK_ROW);
    page.title=phoneLabel(page.title,128);
    page.subtitle=phoneLabel(page.subtitle,192);
    page.body=phoneLabel(page.body,2048);
    const auto& selected=page.choices.at(nav.row());
    page.selected=selected.id;
    page.hint=phoneLabel(selected.id==900?selected.label:text("open"),96);
    return page;
}
}
