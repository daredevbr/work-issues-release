#pragma once
#include "content/Club.hpp"
#include "core/InputName.hpp"

namespace wi::repertoire {
using input::joaat;
// Surveyed references for the club's work offers. The provider interprets all
// pose calibration, applies the tracks and handles input and transitions.
struct HandRest {
    u32 wrist;
    int arm;
    float right,forward,dz;
};

struct Clip {
    std::string_view dictionary, lead, partner;
    float right{}, forward{}, dz{}, turn{}, partnerDz{};
    std::span<const HandRest> supports{};
};

// All clips are references to the player's installed dictionaries. Pole
// offsets are the inverse of the measured grip in Lucia's local frame.
// Inverted poses need a height correction for the hand or foot on the deck.
constexpr std::string_view poleAB = "scripted@businesses@strip_club@joh@pole_dancer@pose_a_and_b";
constexpr std::string_view poleCD = "scripted@businesses@strip_club@joh@pole_dancer@pose_c_and_d";
constexpr auto pole=std::to_array<Clip>({
    {poleAB, "b_high_base_ped_00", {}, 0.000f, -0.390f},
    {poleAB, "a_low_idle_01_ped_00", {}, -0.040f, 0.077f},
    {poleCD, "d_low_base_ped_00", {}, 0.054f, -0.438f},
    {poleAB, "a_high_base_ped_00", {}, -0.210f, 0.061f, 0.102f},
    {poleAB, "b_low_idle_01_ped_00", {}, -0.005f, -0.364f},
    {poleCD, "c_low_base_ped_00", {}, -0.233f, 0.164f},
    {poleAB, "b_high_idle_02_ped_00", {}, 0.008f, -0.394f},
    {poleCD, "d_low_idle_o1_ped_00", {}, 0.113f, -0.423f},
    {poleAB, "b_low_base_ped_00", {}, -0.005f, -0.360f},
    {poleAB, "a_low_idle_02_ped_00", {}, -0.037f, 0.079f},
    {poleCD, "c_high_base_ped_00", {}, -0.126f, -0.368f, 0.108f},
    {poleAB, "b_high_idle_01_ped_00", {}, 0.003f, -0.395f},
    {poleCD, "d_low_idle_02_ped_00", {}, 0.264f, -0.409f},
    {poleAB, "a_low_base_ped_00", {}, -0.040f, 0.079f},
    {poleAB, "b_low_idle_02_ped_00", {}, -0.004f, -0.360f},
    {poleCD, "c_low_idle_01_ped_00", {}, -0.242f, 0.192f}
});

// Standing dances only. These loops have no chair, railing or prop tracks.
constexpr auto floor=std::to_array<Clip>({
    {"ambient@scenarios@stand@dance@twerk@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@twerk@female_b@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@hiphop@sexy@high@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@latin@sexy@low@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@techno@handsinair@high@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@hiphop@low@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@latin@sexy@high@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@rock@sexy@med@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@latin@sexy@handsinair@high@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@techno@sexy@med@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@hiphop@sexy@max@female_a@average@base", "base", {}},
    {"ambient@scenarios@stand@dance@latin@high@female_a@average@base", "base", {}}
});

// The two tracks share the booth reference, not each other's height.
// With leg IK off, the stage boots rest on the same floor in all four poses.
constexpr float bootDz=-.023f;
// Horizontal offsets relative to the bench. dz is relative to the measured cushion surface.
constexpr auto bothHands=std::to_array<HandRest>({
    {joaat("SKEL_R_Hand"),4,.075f,-.002f,-.0075f},
    {joaat("SKEL_L_Hand"),3,-.100f,-.132f,-.0115f}
});
constexpr auto rightHand=std::to_array<HandRest>({
    {joaat("SKEL_R_Hand"),4,.075f,-.028f,-.0085f}
});
constexpr std::string_view privateDict = "scripted@non_interactive_events@club@delights@private_dance@dancer_private_dance";
constexpr Clip seated(std::string_view lead,std::string_view partner) {
    return {privateDict,lead,partner,-.236f,.231f,bootDz,-2.228785f,-.016f,bothHands};
}
constexpr Clip front(std::string_view lead,std::string_view partner) {
    const bool loop=lead.starts_with("loop");
    return {privateDict,lead,partner,loop?-.019f:-.020f,loop?.680f:.570f,bootDz,3.129375f,-.019f,rightHand};
}
constexpr Clip rear(std::string_view lead,std::string_view partner) {
    return {privateDict,lead,partner,-.012f,.601f,bootDz,.083776f,-.019f,rightHand};
}
constexpr Clip embrace(std::string_view lead,std::string_view partner) {
    return {"scripted@non_interactive_events@club@vip@hangout@handsy",
            lead,partner,.235f,.218f,bootDz,1.621411f,-.011f};
}
constexpr auto lap=std::to_array<Clip>({
    seated("loop_top_1m_1f_ped_00","loop_top_1m_1f_ped_01"),
    embrace("handsy_sitting_loop_ped_00","handsy_sitting_loop_ped_01"),
    front("loop_front_1m_1f_ped_00","loop_front_1m_1f_ped_01"),
    rear("loop_rear_1m_1f_ped_00","loop_rear_1m_1f_ped_01"),
    seated("flourish_top_1_1m_1f_ped_00","flourish_top_1_1m_1f_ped_01"),
    embrace("handsy_sitting_idle_01_ped_00","handsy_sitting_idle_01_ped_01"),
    rear("flourish_rear_1_1m_1f_ped_00","flourish_rear_1_1m_1f_ped_01"),
    front("flourish_front_1_1m_1f_ped_00","flourish_front_1_1m_1f_ped_01"),
    seated("flourish_top_2_1m_1f_ped_00","flourish_top_2_1m_1f_ped_01"),
    embrace("handsy_sitting_idle_02_ped_00","handsy_sitting_idle_02_ped_01"),
    front("flourish_front_2_1m_1f_ped_00","flourish_front_2_1m_1f_ped_01"),
    rear("flourish_rear_2_1m_1f_ped_00","flourish_rear_2_1m_1f_ped_01"),
    seated("flourish_top_3_1m_1f_ped_00","flourish_top_3_1m_1f_ped_01"),
    embrace("handsy_sitting_idle_03_ped_00","handsy_sitting_idle_03_ped_01"),
    rear("flourish_rear_3_1m_1f_ped_00","flourish_rear_3_1m_1f_ped_01"),
    front("flourish_front_3_1m_1f_ped_00","flourish_front_3_1m_1f_ped_01")
});

inline std::span<const Clip> collection(Activity kind) {
    switch (kind) {
    case Activity::Pole: return pole;
    case Activity::Group: return floor;
    case Activity::Private: return lap;
    default: return {};
    }
}

}
