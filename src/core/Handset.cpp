#include "Handset.hpp"
#include <algorithm>

namespace wi {
void Handset::open(App app) {
    *this=Handset{};
    owner_=app;
    if (app==App::QoS) screen_=Screen::Directory;
}
Navigation Handset::back() {
    switch (screen_) {
    case Screen::Thread: return Navigation::Close;
    case Screen::Directory:
        if (owner_==App::QoS) return Navigation::Close;
        screen_=Screen::Thread;
        row_=0;
        break;
    case Screen::Club: screen_=Screen::Directory; row_=club_; break;
    case Screen::Rates: screen_=Screen::Club; row_=0; break;
    case Screen::Preferences: screen_=Screen::Club; row_=1; break;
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
    if (screen_!=Screen::Club || !venues[club_].active) return Navigation::Stay;
    screen_=Screen::Preferences;
    row_=0;
    return Navigation::Changed;
}
Navigation Handset::press(Key key,u32 delivered) {
    if (key==Key::None) return Navigation::Stay;
    if (key==Key::Back) return back();
    if (key==Key::Language) return Navigation::Language;
    if (key==Key::Up || key==Key::Down) {
        if (screen_==Screen::Thread) {
            const auto before=page_;
            if (key==Key::Up && page_) --page_;
            if (key==Key::Down && page_+1<delivered && page_<2) ++page_;
            return page_!=before?Navigation::Changed:Navigation::Stay;
        }
        size_t last{};
        switch (screen_) {
        case Screen::Directory: last=venues.size(); break;
        case Screen::Club: last=venues[club_].active?2:0; break;
        case Screen::Preferences: last=preferences.size(); break;
        default: return Navigation::Stay;
        }
        const auto before=row_;
        if (key==Key::Up && row_) --row_;
        if (key==Key::Down && row_<last) ++row_;
        return row_!=before?Navigation::Changed:Navigation::Stay;
    }
    switch (screen_) {
    case Screen::Thread:
        if (page_+1<delivered && page_<2) ++page_;
        else if (readLast(delivered)) {
            screen_=Screen::Directory;
            row_=0;
        } else return Navigation::Stay;
        break;
    case Screen::Directory:
        if (row_==venues.size()) return back();
        return selectClub(row_);
    case Screen::Club:
        if (!venues[club_].active || row_==2) return back();
        if (row_==1) return openPreferences();
        screen_=Screen::Rates;
        break;
    case Screen::Rates: return back();
    case Screen::Preferences:
        return row_<preferences.size()?Navigation::Toggle:back();
    }
    return Navigation::Changed;
}
}
