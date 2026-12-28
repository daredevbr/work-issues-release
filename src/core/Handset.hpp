#pragma once

#include "Career.hpp"
#include "WorkPreferences.hpp"

namespace wi {
enum class App : u32 { Onlygram, QoS };
enum class Screen { Thread, Home, Directory, Club, Preferences, Services, Pay, Edit, Digits, Professions, Reset };
enum class Key { None, Up, Down, Accept, Back, Language };
enum class Navigation { Stay, Changed, Close, Language, Toggle, Guests, Tips, Edit, Save, Reset };

// The link and the tile open the same root. AE owns phone focus.
class Handset {
public:
    static constexpr u32 maxPages=3+4*2;
    void open(App app,u32 first=0);
    Navigation press(Key key,u32 delivered);
    Navigation selectClub(size_t index);
    Navigation openPreferences();
    void edit(Settings::Fees fees) { fees_=fees; }
    Settings::Fees fees() const { return fees_; }
    u32 value() const { return value_; }
    size_t field() const { return field_; }
    App owner() const { return owner_; }
    Screen screen() const { return screen_; }
    size_t row() const { return row_; }
    size_t club() const { return club_; }
    u32 page() const { return page_; }
    bool operator==(const Handset&) const = default;
    bool inQoS() const {
        return screen_!=Screen::Thread;
    }
    bool readLast(u32 delivered) const {
        return screen_==Screen::Thread && delivered>=3 && delivered<=maxPages && page_+1==delivered;
    }
private:
    App owner_=App::Onlygram;
    Screen screen_=Screen::Thread;
    size_t row_{},club_{};
    u32 page_{},value_{};
    size_t field_{};
    Settings::Fees fees_{};
    Navigation back();
};
}
