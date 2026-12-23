#include "host/Prompts.hpp"

namespace wi::host {
namespace {
constexpr u32 contextY=0xD51B784Fu; // VISE's INPUT_CONTEXT_Y
constexpr u32 dpadRight=0x0008;
// Same order as VISE's group_show. The fourth prompt can be hidden by
// other HUD elements. B also goes back from a two- or three-item submenu.
constexpr std::array<u32,4> context{0x5181713Du,0xE3BF959Bu,contextY,0x3B24C470u};
constexpr std::array<u32,4> buttons{0x1000,0x4000,0x8000,0x2000};
u32 conversationButtons() {
    VhPad pad{};
    getPadState(&pad);
    u32 pressed=pad.buttons;
    for (size_t i=0;i<context.size();++i) {
        if (invoke<bool>(n::PAD::IS_CONTROL_PRESSED,0,context[i])) pressed|=buttons[i];
    }
    return pressed;
}
bool keyboardAction() {
    DWORD process{};
    GetWindowThreadProcessId(GetForegroundWindow(),&process);
    return process==GetCurrentProcessId() && (GetAsyncKeyState('U')&0x8000);
}
}
void Prompts::clear() {
    if (group_) ui_.group_close(ui_.ctx,group_);
    if (single_) ui_.prompt_hide(ui_.ctx,single_);
    group_=single_=retryMs_=heldButtons_=0;
    rightHold_={};
    person_={};
    label_.clear();
    options_.clear();
    failed_=armed_=false;
}
bool Prompts::awaitingRelease() {
    if (!releasePending_) return false;
    constexpr u32 actions=0xf000u|0x0004u|dpadRight;
    releasePending_=(conversationButtons()&actions)!=0 || keyboardAction();
    return releasePending_;
}
bool Prompts::target(const std::string& text,u32 dt,Person person) {
    if (awaitingRelease()) return false;
    const bool changed=group_ || !options_.empty() || person_!=person || label_!=text;
    if (changed) {
        clear();
        label_=text;
        person_=person;
    }
    // Standalone interactions at the entrance can be valid but never win
    // focus against the club's own NPC prompts. Use the HUD context API.
    retryMs_=retryMs_>dt ? retryMs_-dt : 0;
    if (!single_ && !retryMs_) {
        if (ui_.size>=offsetof(UI,prompt_show_for)+sizeof(ui_.prompt_show_for) && ui_.prompt_show_for)
            ui_.prompt_show_for(ui_.ctx,text.c_str(),contextY,&single_);
        if (!single_) ui_.prompt_show(ui_.ctx,text.c_str(),&single_);
        retryMs_=1000;
        if (diagnostics_) log("Prompt "+label_+" id="+std::to_string(single_));
    }
    // The independent shortcut remains usable if a native prompt is hidden.
    // Require release on entry or target change, including after clock-in.
    VhPad pad{};
    const bool connected=getPadState(&pad)!=FALSE;
    const bool right=(pad.buttons&dpadRight)!=0;
    const bool key=keyboardAction();
    if (!key && !right) armed_=true;
    // The game's own action on Right slows GET_GAME_TIMER at the desk.
    // Keep activity time scaled, but time the shortcut with the input clock.
    const auto now=right ? invoke<u32>(n::MISC::_GET_GAME_TIMER_NON_SCALED_CLIPPED) : 0u;
    const bool shortcut=rightHold_.update(connected && (!right || pad.buttons==dpadRight),right,now);
    int pressed=0;
    if (single_ && !changed && ui_.prompt_pressed(ui_.ctx,single_,&pressed)!=VISE_OK) {
        ui_.prompt_hide(ui_.ctx,single_);
        single_=0;
        retryMs_=500;
    }
    if (!pressed && !(armed_ && key) && !shortcut) return false;
    if (diagnostics_) log("Activated "+label_+(pressed?" (context)":key?" (U)":" (pad)"));
    clear();
    return true;
}
int Prompts::choices(std::initializer_list<Option> items,bool conversation) {
    if (awaitingRelease()) return 0;
    if (!items.size() || items.size()>4) { clear(); failed_=true; return 0; }
    if (!label_.empty() || items.size()!=options_.size() ||
        !std::equal(items.begin(),items.end(),options_.begin(),[](auto& a,auto& b) {
            return a.value==b.value && a.label==b.label;
        })) clear();
    if (!group_) {
        options_=items;
        if (conversation) heldButtons_=conversationButtons();
        std::array<const char*,4> labels{};
        for (size_t i=0;i<items.size();++i) labels[i]=options_[i].label.c_str();
        failed_=ui_.group_show(ui_.ctx,"",labels.data(),static_cast<u32>(items.size()),&group_)!=VISE_OK;
        if (diagnostics_) {
            std::string list="Choices "+std::to_string(group_);
            for (const auto& option:options_) list+=" | "+option.label;
            log(list);
        }
        return 0;
    }
    int index{};
    if (ui_.group_poll(ui_.ctx,group_,&index)!=VISE_OK) { clear(); failed_=true; return 0; }
    if (index>0) group_=0; // Native selection consumes the group.
    if (!index && conversation) {
        const u32 down=conversationButtons();
        const u32 pressed=down & ~heldButtons_;
        heldButtons_=down;
        if (pressed&buttons.back()) index=static_cast<int>(items.size());
        else for (size_t i=0;i<items.size();++i) {
            if (pressed&buttons[i]) { index=static_cast<int>(i+1); break; }
        }
    }
    if (index<=0 || size_t(index)>options_.size()) return 0;
    const int value=options_.at(size_t(index-1)).value;
    if (diagnostics_) log("Selected "+options_.at(size_t(index-1)).label);
    clear();
    return value;
}
}
