#include "Handset.hpp"

namespace wi {
void Handset::open(App app,u32 first) {
    *this=Handset{};
    owner_=app;
    if (app==App::QoS) screen_=Screen::Home;
    else if (first<maxPages) page_=first;
}
Navigation Handset::back() {
    switch (screen_) {
    case Screen::Thread:
    case Screen::Home: return Navigation::Close;
    case Screen::Directory: screen_=Screen::Home; row_=0; break;
    case Screen::Preferences: screen_=Screen::Home; row_=1; break;
    case Screen::Club: screen_=Screen::Directory; row_=club_; break;
    case Screen::Services: screen_=Screen::Preferences; row_=1; break;
    case Screen::Pay: screen_=Screen::Preferences; row_=2; break;
    case Screen::Edit: screen_=Screen::Pay; row_=club_; break;
    case Screen::Digits: screen_=Screen::Edit; row_=field_; value_=0; break;
    case Screen::Professions: screen_=Screen::Preferences; row_=3; break;
    case Screen::Reset: screen_=Screen::Professions; row_=0; break;
    }
    return Navigation::Changed;
}
Navigation Handset::selectClub(size_t index) {
    if (screen_!=Screen::Directory || index>=venues.size()) return Navigation::Stay;
    club_=index;
    row_=0;
    screen_=Screen::Club;
    return Navigation::Changed;
}
Navigation Handset::openPreferences() {
    if (screen_!=Screen::Home) return Navigation::Stay;
    screen_=Screen::Preferences;
    row_=0;
    return Navigation::Changed;
}
Navigation Handset::press(Key key,u32 delivered) {
    if (key==Key::None) return Navigation::Stay;
    if (key==Key::Back) return back();
    if (key==Key::Language) return Navigation::Language;
    if (screen_==Screen::Thread) {
        if (!delivered || delivered>maxPages || page_>=delivered) return Navigation::Stay;
        if (key==Key::Up && page_) --page_;
        else if (key==Key::Accept && readLast(delivered)) open(App::QoS);
        else if ((key==Key::Down || key==Key::Accept) && page_+1<delivered) ++page_;
        else return Navigation::Stay;
        return Navigation::Changed;
    }
    if (key==Key::Up || key==Key::Down) {
        size_t last{};
        switch (screen_) {
        case Screen::Home: last=2; break;
        case Screen::Directory: last=venues.size(); break;
        case Screen::Preferences: last=5; break;
        case Screen::Services: last=3; break;
        case Screen::Pay: last=venues.size()+1; break;
        case Screen::Edit: last=3; break;
        case Screen::Digits: last=12; break;
        case Screen::Professions:
        case Screen::Reset: last=1; break;
        default: return Navigation::Stay;
        }
        const auto before=row_;
        if (key==Key::Up && row_) --row_;
        if (key==Key::Down && row_<last) ++row_;
        return row_!=before?Navigation::Changed:Navigation::Stay;
    }
    if (key!=Key::Accept) return Navigation::Stay;
    const auto go=[&](Screen next){ screen_=next; row_=0; return Navigation::Changed; };
    switch (screen_) {
    case Screen::Home:
        if (row_==1) return openPreferences();
        return row_?back():go(Screen::Directory);
    case Screen::Directory: return row_==venues.size()?back():selectClub(row_);
    case Screen::Club: return back();
    case Screen::Preferences:
        switch (row_) {
        case 0: return Navigation::Toggle;
        case 1: return go(Screen::Services);
        case 2: return go(Screen::Pay);
        case 3: return go(Screen::Professions);
        case 4: return Navigation::Language;
        default: return back();
        }
    case Screen::Services:
        if (!row_) return Navigation::Guests;
        return row_<=2?Navigation::Toggle:back();
    case Screen::Pay:
        if (row_>=venues.size()) return row_==venues.size()?Navigation::Tips:back();
        club_=row_;
        go(Screen::Edit);
        return Navigation::Edit;
    case Screen::Edit:
        if (row_>1) return row_==2?Navigation::Save:back();
        field_=row_;
        value_=0;
        return go(Screen::Digits);
    case Screen::Digits:
        // All editing stays in this visit. Only Save on the parent page persists it.
        if (row_<10) {
            if (value_>=100000 || (!row_ && !value_)) return Navigation::Stay;
            value_=value_*10+u32(row_);
        } else if (row_==10) {
            if (!value_) return Navigation::Stay;
            value_/=10;
        } else {
            if (row_==11) {
                if (!value_) return Navigation::Stay;
                (field_?fees_.extra:fees_.dance)=value_;
            }
            return back();
        }
        return Navigation::Changed;
    case Screen::Professions: return row_?back():go(Screen::Reset);
    case Screen::Reset: return row_==1?Navigation::Reset:back();
    default: return Navigation::Stay;
    }
}
}
