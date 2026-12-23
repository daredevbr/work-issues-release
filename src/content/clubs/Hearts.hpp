#pragma once
#include "content/Club.hpp"

namespace wi::club::hearts {
// Measured against the storefront F3CCA870. See docs/knowledge/CLUBE.md.
inline constexpr Point desk{-698.04f,1197.70f,3.37f};
inline constexpr Point lobby{-698.50f,1194.53f,3.56f};
inline constexpr std::array counters{Counter{lobby,3.65f},Counter{desk,2.85f}};
// The third dancer's marker lies between the physical cylinders.
inline constexpr std::array poles{
    Pose{{-684.5690f,1218.8345f,3.800f},5.8742f},
    Pose{{-682.1503f,1219.6676f,3.802f},2.9630f}
};
inline constexpr std::array booths{
    Bench{Pose{{-684.06f,1231.40f,6.585f},2.74f},6.0765f},
    Bench{Pose{{-678.21f,1228.64f,6.585f},2.79f},6.0765f}
};
// Ground at 5.619. Keep the room locations independent of the banquettes.
// The low objects in this room are audio equipment. In the vestibule the
// wide, seemingly solid panels are doors. Do not offer these as furniture.
inline constexpr std::array soundWall{Fixture{"wall",{{-696.101f,1211.485f,5.61938f},-.43633f}}};
inline constexpr std::array rooms{
    Room{{{-696.56f,1210.13f,6.57f},1.13446f},0x549F8A76u,5.61938f,soundWall},
    Room{{{-689.74f,1197.25f,6.57f},2.70526f},0x2647DC27u,5.61938f}
};
inline constexpr u64 stageDancer=0x4280DAAFAEE27BD2ull;
inline constexpr u64 dancers[]{stageDancer,0x56B067BC55B53E42ull};
inline constexpr u64 attendants[]{0x08DF843E0D78A193ull};
inline constexpr Layout layout{
    Venue::Hearts,{{-716,1182,.4f},{-662,1246,12.5f}}, {-695.f,1204.2f,3.6f},
    counters,poles,booths,rooms,dancers,attendants,"desk","arrival","clockin"
};
}
