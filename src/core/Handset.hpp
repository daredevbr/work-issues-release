#pragma once

#include "Career.hpp"
#include "WorkPreferences.hpp"

namespace wi {
enum class App : u32 { Onlygram, QoS };
enum class Screen { Thread, Directory, Club, Rates, Preferences };
enum class Key { None, Up, Down, Accept, Back, Language };
enum class Navigation { Stay, Changed, Close, Language, Toggle };

// AE owns the inbox. A linked visit keeps the original conversation underneath
// QoS, while a shortcut visit goes straight back to the home grid.
class Handset {
public:
    void open(App app);
    Navigation press(Key key,u32 delivered);
    Navigation selectClub(size_t index);
    Navigation openPreferences();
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
        return screen_==Screen::Thread && page_==2 && delivered==3;
    }
private:
    App owner_=App::Onlygram;
    Screen screen_=Screen::Thread;
    size_t row_{},club_{};
    u32 page_{};
    Navigation back();
};
}
