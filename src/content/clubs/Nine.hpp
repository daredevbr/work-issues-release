#pragma once
#include "content/Club.hpp"

namespace wi::club::nine {
// Nine1Nine. Exterior POI A8A68D7B. The cashier faces east behind the
// right-hand entrance. There is a second bar using the same staff model.
inline constexpr Point desk{-674.05f,474.52f,3.574f};
inline constexpr std::array counters{Counter{desk,2.28f},Counter{{-671.97f,474.12f,3.57f},1.63f}};
inline constexpr u64 attendants[]{0x97E7DFC2839B9C16ull};
inline constexpr u64 dancers[]{0xFCEB0D55B80DCC92ull,0xE40E6405A4E8DE3Cull};
// The only verified cylinder is in the curtained room beyond the last
// upstairs booth. Use the door as the approach and leave its lock untouched.
inline constexpr std::array poles{Pose{{-674.3512f,506.6612f,7.573f},1.65806f}};
inline constexpr std::array approaches{Counter{{-673.97f,504.18f,7.57f},1.67f,.80f}};
// Facing the aisle, about 30 cm behind the front of each cushion. The
// reference is the local floor + 96.6 cm. Keep the independent actor offsets.
inline constexpr std::array booths{
    Bench{Pose{{-671.82f,504.20f,7.599f},3.22886f},7.081f},
    Bench{Pose{{-671.53f,500.90f,7.599f},3.22886f},7.081f},
    Bench{Pose{{-671.24f,497.62f,7.599f},3.22886f},7.081f},
    Bench{Pose{{-670.96f,494.34f,7.599f},3.22886f},7.081f}
};
// Side alcoves off the mezzanine. Leave the VIP pole and all benches free.
inline constexpr std::array eastWall{Fixture{"wall",{{-673.8953f,488.7813f,6.63256f},.08727f}}};
inline constexpr std::array westWall{Fixture{"wall",{{-689.9090f,491.6370f,6.63256f},1.65806f}}};
inline constexpr std::array rooms{
    Room{{{-673.83f,487.64f,7.583f},.08727f},0x0BE8663Du,6.63256f,eastWall,
         Box{{-675.04f,486.14f,6.9f},{-672.28f,489.30f,8.64f}}},
    Room{{{-689.02f,491.72f,7.583f},1.65806f},0x0BE8663Du,6.63256f,westWall,
         Box{{-690.33f,490.30f,6.93f},{-687.34f,493.41f,8.77f}}}
};
inline constexpr std::array decks{
    Box{{-687.4f,470.1f,7.06f},{-676.47f,484.60f,8.45f}}
};
inline constexpr Layout layout{
    Venue::Nine,{{-692.4f,464.8f,1.87f},{-669.3f,509.65f,8.95f}},
    {-683.8f,479.2f,3.6f},counters,poles,booths,rooms,dancers,attendants,
    "desk_nine","arrival_nine","clockin_nine","guide_nine",
    {1.02f,.62f,2.22f},approaches,decks
};
}
