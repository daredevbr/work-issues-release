#pragma once
#include "content/Club.hpp"

namespace wi::club {
// A survey covers one social area, not a club, room key or prompt radius.
// The AE is responsible for live obstacles, posture, playback and restoration.
struct DanceFloor {
    Venue venue{};
    u32 index{}, room{};
    Box area{};
    float floorZ{};
    bool surveyed{}, pairedTracks{};
};
struct DanceSpot {
    DanceFloor floor;
    Point guest;
    Point middle;
};

// Fixed surveys are optional. An empty catalogue permits a new local
// measurement only while AE confirms the paired tracks are supported.
std::span<const DanceFloor> danceFloors();

constexpr bool usable(const Layout& site,const DanceFloor& floor) {
    const auto [lo,hi]=floor.area;
    if (!floor.surveyed || !floor.pairedTracks || floor.venue!=site.id ||
        !floor.index || floor.index>255 || !floor.room || floor.room==0xffffffffu ||
        !site.bounds.contains(lo) || !site.bounds.contains(hi) ||
        lo.x>=hi.x || lo.y>=hi.y || lo.z>=hi.z ||
        !(floor.floorZ>=site.bounds.low.z && floor.floorZ<hi.z)) return false;
    // Reject overlaps with other known uses, even if the two current roots
    // happen to be on the clear side of such a box.
    auto touches=[&](Point p,float radius,float dz) {
        const Point q{std::clamp(p.x,lo.x,hi.x),std::clamp(p.y,lo.y,hi.y),std::clamp(p.z,lo.z,hi.z)};
        return within(q,p,radius,dz);
    };
    auto overlap=[&](Box b) {
        return lo.x<=b.high.x && hi.x>=b.low.x && lo.y<=b.high.y && hi.y>=b.low.y &&
               lo.z<=b.high.z && hi.z>=b.low.z;
    };
    for (const auto& c:site.counters) if (touches(c.at,c.range,c.floorTolerance)) return false;
    for (const auto& c:site.poleEntrances) if (touches(c.at,c.range,c.floorTolerance)) return false;
    for (const auto& p:site.poles) if (touches(p.at,4.5f,1.35f)) return false;
    for (const auto& z:site.poleZones) if (overlap(z.approach)) return false;
    for (const auto& b:site.booths) if (touches(b.at,site.boothSpace.side,1.45f)) return false;
    for (const auto& r:site.rooms) {
        if (r.interior ? overlap(*r.interior) : touches(r.anchor.at,2.65f,1.45f)) return false;
    }
    return true;
}

constexpr std::optional<DanceSpot> matchFloor(const Layout& site,std::span<const DanceFloor> floors,
                                              u32 playerRoom,u32 guestRoom,Point lead,Point guest) {
    if (!playerRoom || playerRoom!=guestRoom) return {};
    const float dx=lead.x-guest.x,dy=lead.y-guest.y,dz=lead.z-guest.z;
    const float span=dx*dx+dy*dy;
    if (!(span>=.65f*.65f && span<=1.60f*1.60f && dz>=-.25f && dz<=.25f)) return {};
    std::optional<DanceSpot> result;
    for (const auto& f:floors) {
        if (f.venue!=site.id || f.room!=playerRoom) continue;
        auto in=[&](Point p) {
            const auto& a=f.area;
            return a.contains(p) && p.x>=a.low.x+.55f && p.y>=a.low.y+.55f &&
                   p.x<=a.high.x-.55f && p.y<=a.high.y-.55f &&
                   p.z>=f.floorZ+.45f && p.z<=f.floorZ+1.4f;
        };
        if (!in(lead) || !in(guest)) continue;
        if (result || !usable(site,f)) return {};
        for (const auto& other:floors)
            if (&other!=&f && other.venue==f.venue && other.index==f.index) return {};
        result=DanceSpot{f,guest,{(lead.x+guest.x)*.5f,(lead.y+guest.y)*.5f,(lead.z+guest.z)*.5f}};
    }
    return result;
}

// A live strip belongs to a single proposal. Reuse the sealed bounds while
// asking and playing. AE checks obstacles, posture and actual track support.
constexpr std::optional<DanceSpot> measuredFloor(const Layout& site,u32 room,u32 other,
        Point lead,Point guest,float leadZ,float middleZ,float guestZ,u32 index) {
    if (!(leadZ>=middleZ-.12f && leadZ<=middleZ+.12f &&
          guestZ>=middleZ-.12f && guestZ<=middleZ+.12f)) return {};
    for (const auto& area:site.rooms) if (area.key==room) return {};
    // Leave a small allowance for idle motion beyond AE's 55 cm margin.
    constexpr float edge=.75f;
    const Box area{{std::min(lead.x,guest.x)-edge,std::min(lead.y,guest.y)-edge,middleZ},
                   {std::max(lead.x,guest.x)+edge,std::max(lead.y,guest.y)+edge,
                    std::min(site.bounds.high.z,middleZ+1.4f)}};
    const DanceFloor f{site.id,index,room,area,middleZ,true,true};
    return matchFloor(site,{&f,1},room,other,lead,guest);
}
}
