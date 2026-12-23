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
std::string PhoneView::title() const {
    switch (nav.screen()) {
    case Screen::Thread: return text("name");
    case Screen::Directory: return text("queen");
    case Screen::Club: return std::string(venues[nav.club()].name);
    case Screen::Rates: return text("rates");
    case Screen::Preferences: return text("preferences");
    }
    return {};
}
std::string PhoneView::primary() const {
    switch (nav.screen()) {
    case Screen::Thread:
        if (nav.readLast(save.messages)) return text(journal.qos(true)?"open_qos":"save_error");
        return text(nav.page()+1<save.messages?"next":"writing");
    case Screen::Directory: return text(nav.row()==venues.size()?"back":"open");
    case Screen::Club:
        if (!venues[nav.club()].active || nav.row()==2) return text("back");
        return text(nav.row()?"preferences":"open_rates");
    case Screen::Rates: return text("back");
    case Screen::Preferences:
        if (nav.row()==preferences.size()) return text("back");
        if (!optionAvailable(nav.row())) return text("disabled");
        return text(journal.options()->enabled(preferences[nav.row()])?"turn_off":"turn_on");
    }
    return {};
}
std::string PhoneView::status(size_t index) const {
    if (!venues[index].active) return text("soon");
    const auto open=journal.access(venues[index].id);
    if (open==Access::StoryLocked) return text("club_story");
    if (open!=Access::Open) return text(open==Access::Closed?"club_closed":"club_unknown");
    return text(journal.workingAt(venues[index].id)?"on_shift":"active_club");
}
std::string PhoneView::historyStatus() const {
    if (!journal.data()) return text("data_error");
    if (journal.pending()) return text("data_pending");
    if (nav.screen()==Screen::Club && journal.access(venues[nav.club()].id)!=Access::Open)
        return status(nav.club());
    return {};
}
std::string PhoneView::optionLabel(size_t index) const {
    switch (preferences[index]) {
    case Preference::QoSShortcut: return text("show_qos");
    case Preference::PrivateDances: return text("offer_private");
    case Preference::Extras: return text("offer_extra");
    }
    return {};
}
std::string PhoneView::optionValue(size_t index) const {
    if (!journal.options()) return "–";
    if (!optionAvailable(index)) return text("disabled");
    return text(journal.options()->enabled(preferences[index])?"enabled":"disabled");
}
bool PhoneView::optionAvailable(size_t index) const {
    return journal.options() && (cfg.phoneTile || preferences[index]!=Preference::QoSShortcut);
}
std::string PhoneView::optionHint() const {
    if (!journal.options()) return text("options_missing");
    if (nav.row()==0 && !cfg.phoneTile) return text("shortcut_config");
    if (nav.row()==0) return text("shortcut_help");
    if (!cfg.directExtras && nav.row()==2) return text("extra_after");
    return text("offers_help");
}
std::vector<PhoneView::Row> PhoneView::rows() const {
    if (nav.screen()==Screen::Rates) {
        const auto range=cash(cfg.tipLow)+" - "+cash(cfg.tipHigh);
        const auto seconds=[](u32 ms){return std::to_string(ms/1000)+" s";};
        const bool dance=journal.offers(Activity::Private);
        return {{text("fee"),dance?cash(cfg.privateFee):text("disabled")},
                {text("duration"),dance?seconds(cfg.privateMs):"–"},
                {text("extra_fee"),journal.offers(Activity::Extra)?cash(cfg.extraFee):text("disabled")},
                {text("tip_period"),seconds(cfg.tipMs)},
                {text("pole_rate"),range},
                {text("floor"),cfg.groupTips?range:text("off")},
                {text("in_private"),dance && cfg.privateTips?range:text("off")}};
    }
    if (nav.screen()!=Screen::Club || !venues[nav.club()].active || !journal.data()) return {};
    const auto& stats=journal.data()->clubs[nav.club()];
    return {{text("tips_earned"),cash(stats.tips)},
            {text("shifts"),std::to_string(stats.shifts)},
            {text("clients"),std::to_string(stats.clients)},
            {text("services"),std::to_string(stats.services())},
            {text("privates"),std::to_string(stats.privateDances)},
            {text("extras_count"),std::to_string(stats.extras)}};
}

PhonePage PhoneView::compose() const {
    PhonePage page;
    page.title=phoneLabel(title(),128);
    page.hint=phoneLabel(primary(),96);
    const auto choice=[&](u32 id,const std::string& label,std::string detail={},u32 flags=0) {
        page.choices.push_back({id,flags,phoneLabel(label,192),phoneLabel(detail,192)});
    };
    switch (nav.screen()) {
    case Screen::Thread:
        page.subtitle=phoneLabel(text("private_chat")+"   "+std::to_string(nav.page()+1)+" / 3   "+language(),192);
        for (const auto& line:messages::beat(nav.page()))
            page.messages.push_back({line.self,text(line.key)});
        if (nav.readLast(save.messages) && (!cfg.phoneTile || !journal.options() ||
                !journal.options()->enabled(Preference::QoSShortcut)))
            page.body=text("open_via_chat");
        return page; // A thread receives events on row zero.
    case Screen::Directory:
        page.subtitle=text("clubs")+"   "+language();
        for (size_t i=0;i<venues.size();++i)
            choice(100+u32(i),std::string(venues[i].name),status(i));
        break;
    case Screen::Club:
        page.subtitle=status(nav.club());
        if (!venues[nav.club()].active) { page.body=text("soon_body"); break; }
        if (journal.data())
            page.body=text("total_earned")+"   "+cash(journal.data()->clubs[nav.club()].earned)+"\n";
        for (const auto& item:rows()) page.body+=item.label+"   "+item.value+"\n";
        page.body+=journal.workingAt(venues[nav.club()].id)?
            text("shift_live")+"   "+cash(journal.earnings()):text("service_note");
        if (!historyStatus().empty() && historyStatus()!=page.subtitle)
            page.body+="\n"+historyStatus();
        choice(201,text("open_rates"));
        choice(202,text("preferences"));
        break;
    case Screen::Rates:
        page.subtitle=std::string(venues[nav.club()].name);
        for (const auto& item:rows()) page.body+=item.label+"   "+item.value+"\n";
        break;
    case Screen::Preferences:
        page.subtitle=std::string(venues[nav.club()].name);
        page.body=optionHint();
        for (size_t i=0;i<preferences.size();++i) {
            const u32 flags=!optionAvailable(i)?AE_OG_DISABLED:
                (journal.options()->enabled(preferences[i])?AE_OG_MARKED:0);
            choice(300+u32(preferences[i]),optionLabel(i),optionValue(i),flags);
        }
        break;
    }
    choice(900,text("back"),{},AE_OG_BACK_ROW);
    page.subtitle=phoneLabel(page.subtitle,192);
    page.body=phoneLabel(page.body,2048);
    page.selected=page.choices.at(nav.row()).id;
    return page;
}
}
