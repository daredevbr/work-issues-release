#pragma once
#include "content/Club.hpp"

namespace wi::club::delights {
// Port Gellhorn. Exterior CF7E7A01. Use the ticket window on the player's
// right after entering. The kitchen and the bar have separate functions.
inline constexpr Point desk{-6364.03f,3589.50f,7.63f};
// Stable 64-bit map IDs measured on both sides of the story closure.
// These are the two comind_08a leaves. Do not use the prop model hashes.
inline constexpr u64 entrance[]{0xFC187B67101BCA92ull,0xF5FF134BDC46163Full};
inline constexpr std::array counters{Counter{desk,2.00f},Counter{{-6366.05f,3589.35f,7.63f},1.35f}};
// Ticket agents use the same ambient models as the club's security.
// Only the person in the ticket window can be addressed as an attendant.
inline constexpr Point ticketWindow{-6363.74f,3591.60f,7.72f};
inline constexpr u64 ticketAgent=0xF409F72CEE49EDE6ull;
inline constexpr u64 ticketAgentAlt=0x1FBF3726A9B86031ull;
inline constexpr std::array staffPosts{
    StaffPost{ticketAgent,{ticketWindow,.95f}},StaffPost{ticketAgentAlt,{ticketWindow,.95f}}
};
inline constexpr u64 attendants[]{ticketAgent,ticketAgentAlt,0xD4FA421C0848E9BFull,0x1658EFE04FFBAD08ull};
inline constexpr u64 dancers[]{0x56B067BC55B53E42ull};
// Ambient adult patrons observed in this venue. ClubWorld still checks the
// actual entity, its ownership, current activity and independent adult eligibility.
inline constexpr u64 patrons[]{
    0xA408011B02B9EB48ull,0xBC385C3D47EC9E43ull, // genpoprural low / mid
    0x964E50D3F75B1144ull,0xD224E0DA84676162ull  // trailerpark / urbanredneck
};
// Stage surface 7.090. Three instances of 1D84D0905E53E147 and a fourth
// cylinder built into the east platform. A fifth is inside the lounge,
// at floor level. The DJ booth is not a pole.
inline constexpr std::array poles{
    Pose{{-6376.6926f,3560.3723f,8.030f},.04363f},
    Pose{{-6372.6272f,3560.5500f,8.030f},.04363f},
    Pose{{-6374.5830f,3558.5240f,8.030f},.04363f},
    Pose{{-6365.2862f,3573.3911f,8.030f},1.61443f},
    Pose{{-6380.7392f,3559.1367f,7.629f},.04363f}
};
inline constexpr u64 headliner=0x63073D1EE4A0783Aull; // cs_vicki
inline constexpr PoleZone stage{{{-6378.12f,3557.2f,7.02f},{-6369.7f,3564.45f,8.73f}},.74f,headliner};
inline constexpr std::array zones{
    stage,stage,stage,
    PoleZone{{{-6369.2f,3569.6f,7.02f},{-6361.6f,3577.3f,8.73f}},1.95f},
    PoleZone{{{-6383.16f,3556.9f,7.02f},{-6378.28f,3560.75f,8.33f}}}
};
// The three sofas surround the same open floor. The fourth is across the
// divider and faces north. Do not carry the stage elevation into this room.
inline constexpr std::array booths{
    Bench{Pose{{-6380.60f,3557.53f,7.655f},.04363f},7.152f},
    Bench{Pose{{-6382.47f,3558.84f,7.655f},-1.52716f},7.152f},
    Bench{Pose{{-6378.99f,3559.35f,7.655f},1.61443f},7.152f},
    Bench{Pose{{-6379.41f,3561.52f,7.655f},.04363f},7.140f}
};
// The room behind the partition has a real 45 cm seat. The scanner
// reports its back as a bed. The green room has a continuous east wall.
inline constexpr std::array bench{Fixture{"bench",{{-6379.41f,3561.52f,7.140f},.04363f}}};
inline constexpr std::array greenWall{Fixture{"wall",{{-6360.9869f,3563.274f,6.68857f},-1.52716f}}};
inline constexpr std::array rooms{
    Room{{{-6381.78f,3562.23f,7.639f},-1.52716f},0xCDDD2BCFu,6.68857f,bench,
         Box{{-6383.22f,3560.89f,6.91f},{-6378.29f,3564.23f,8.80f}}},
    Room{{{-6362.49f,3563.05f,7.639f},1.61443f},0x27834294u,6.68857f,greenWall,
         Box{{-6365.40f,3561.81f,6.91f},{-6360.71f,3565.00f,8.80f}}},
    Room{{{-6384.85f,3584.25f,7.639f},-1.52716f},0xF6B31E9Au,6.68857f,{},
         Box{{-6386.3f,3582.26f,6.91f},{-6381.6f,3586.01f,8.80f}}}
};
inline constexpr Layout layout{
    Venue::Delights,{{-6387.5f,3556.24f,6.3f},{-6360.70f,3595.40f,9.32f}},
    {-6371.6f,3572.4f,7.5f},counters,poles,booths,rooms,dancers,attendants,
    "desk_delights","arrival_delights","clockin_delights","guide_delights",
    // Keep both standing roots on the seat side of the lounge pole.
    {1.02f,.63f,1.50f,.51f,1.15f},{},{},patrons,zones,entrance,staffPosts
};
}
