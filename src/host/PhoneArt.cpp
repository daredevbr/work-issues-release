#include "host/PhoneArt.hpp"

#include <algorithm>
#include <cmath>

namespace wi::host::art {
namespace {
// Own RGBA artwork for the VISE picture registry. Sample at 4x resolution
// so the curves remain readable at the small size of a home-grid tile.
bool disk(float x,float y,float r) { return x*x+y*y<=r*r; }
bool mask(float x,float y) {
    return disk(std::max(std::abs(x-48)-26,0.f),std::max(std::abs(y-48)-26,0.f),22);
}
bool spade(float x,float y) {
    const float d=std::abs(x-48);
    if (y>11 && y<24 && d<14 && y>12+std::min(d,14-d)*.94f) return true;
    return (y>=28 && y<=48 && d<(y-28)*1.2f) ||
        disk(d-13.7f,y-53,14.6f) ||
        (y>=51 && y<79 && d<2.65f+std::pow((y-53)*.13f,2.f));
}
Pixels make() {
    Pixels pixels{};
    for (u32 j=0;j<side;++j) for (u32 i=0;i<side;++i) {
        unsigned visible{},ink{};
        for (int sy=0;sy<4;++sy) for (int sx=0;sx<4;++sx) {
            const float x=i+(sx+.5f)*.25f,y=j+(sy+.5f)*.25f;
            if (!mask(x,y)) continue;
            ++visible;
            if (spade(x,y)) ++ink;
        }
        if (!visible) continue;
        const float t=(i*.35f+j*.65f)/side;
        const auto bg=std::array{105-78*t,39-26*t,101-52*t};
        const auto fg=std::array{255.f,240-70*t,178-72*t};
        auto* p=pixels.data()+4*(j*side+i);
        for (size_t c=0;c<3;++c)
            p[c]=static_cast<std::uint8_t>(bg[c]+(fg[c]-bg[c])*ink/visible);
        p[3]=static_cast<std::uint8_t>(255*visible/16);
    }
    return pixels;
}
}
const Pixels& shortcutIcon() {
    static const Pixels queen=make();
    return queen;
}
}
