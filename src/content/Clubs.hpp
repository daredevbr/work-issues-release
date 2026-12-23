#pragma once
#include "content/clubs/Hearts.hpp"
#include "content/clubs/Nine.hpp"
#include "content/clubs/Delights.hpp"
#include "core/Career.hpp"

namespace wi::club {
inline constexpr std::array layouts{hearts::layout,nine::layout,delights::layout};
constexpr const Layout* locate(Point p) {
    for (const auto& club:layouts) if (club.bounds.contains(p)) return &club;
    return nullptr;
}
constexpr const Layout* layoutFor(Venue id) {
    for (const auto& club:layouts) if (club.id==id) return &club;
    return nullptr;
}
constexpr const Bench* benchAt(Point origin) {
    if (const auto* site=locate(origin))
        for (const auto& seat:site->booths) if (within(origin,seat.at,.02f)) return &seat;
    return nullptr;
}
// An active QoS entry must have usable geometry before a build can ship.
static_assert([] {
    for (const auto& item:venues) {
        const auto* site=layoutFor(item.id);
        if (!site) {
            if (item.active) return false;
            continue;
        }
        if (site->counters.empty() || site->rooms.empty() || site->booths.empty() ||
            site->dancers.empty() || site->attendants.empty() ||
            !site->bounds.contains(site->interiorSample)) return false;
        for (const auto& desk:site->counters) if (locate(desk.at)!=site) return false;
        for (const auto& pole:site->poles) if (locate(pole.at)!=site) return false;
        if (!site->poleZones.empty() && site->poleZones.size()!=site->poles.size()) return false;
        for (size_t i=0;i<site->poleZones.size();++i)
            if (!site->poleZones[i].approach.contains(site->poles[i].at)) return false;
        for (const auto& seat:site->booths)
            if (locate(seat.at)!=site || benchAt(seat.at)!=&seat ||
                seat.at.z-seat.cushionZ<.47f || seat.at.z-seat.cushionZ>.56f) return false;
        for (const auto& room:site->rooms) {
            const auto at=room.anchor.at;
            if (!room.key || at.z-room.floorZ<.90f || at.z-room.floorZ>1.f ||
                locate(at)!=site || (room.interior && !room.interior->contains(at))) return false;
            for (const auto& f:room.fixtures) {
                const auto p=f.surface.at;
                if (!within(p,room.floor().at,2.65f,1.15f) || locate(p)!=site ||
                    p.z<room.floorZ || (f.type!="wall" && f.type!="bench" && f.type!="chair" &&
                    f.type!="table" && f.type!="bed")) return false;
            }
        }
    }
    return true;
}());
}
