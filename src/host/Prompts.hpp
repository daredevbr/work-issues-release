#pragma once
#include "core/ButtonHold.hpp"

#include "host/Platform.hpp"
#include <initializer_list>

namespace wi::host {
// Exactly one context prompt or one group of contextual actions. All ids
// are owned by this script. No global clear / unregister-all calls.
struct Option { int value; std::string label; };
class Prompts {
public:
    explicit Prompts(UI& ui,bool diagnostics) : ui_(ui), diagnostics_(diagnostics) {}
    static bool focused();
    void clear();
    // A native group may consume a held button before group_poll reports it.
    // Do not even register a new group until the previous input is neutral.
    void afterScene() { clear(); releasePending_=true; }
    bool target(const std::string& text,u32 dt,Person person={});
    int choices(std::initializer_list<Option> items,bool conversation=false);
    bool failed() const { return failed_; }
    bool showing() const { return single_ || group_; }
    bool choosing() const { return group_!=0; }
private:
    static bool keyboardAction();
    bool awaitingRelease();
    UI& ui_;
    u32 group_{},single_{},retryMs_{};
    ButtonHold<550> rightHold_;
    u32 heldButtons_{};
    Person person_{};
    std::string label_;
    std::vector<Option> options_;
    bool diagnostics_{},failed_{},armed_{},releasePending_{};
};
}
