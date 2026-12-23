#pragma once

#include "core/Types.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

namespace wi {
struct Point { float x{}, y{}, z{}; };
struct Pose { Point at; float yaw{}; };
constexpr float distance2(Point a, Point b) {
    const float x = a.x-b.x, y = a.y-b.y, z = a.z-b.z;
    return x*x+y*y+z*z;
}
constexpr bool within(Point a, Point b, float range, float floorTolerance=1.45f) {
    return a.z - b.z <= floorTolerance && b.z - a.z <= floorTolerance &&
           distance2(a,b) <= range*range;
}
inline Point offset(Pose at, float right, float forward, float dz=0) {
    const auto c = std::cos(at.yaw), s = std::sin(at.yaw);
    return {at.at.x + c*right - s*forward, at.at.y + s*right + c*forward, at.at.z + dz};
}

namespace club {
constexpr u32 lucia = 0xD058819F, jason = 0x072B3FF4;
constexpr u32 build = 0x6AF783D4;
// Geometry is expressed in the game's world axes. Headings are radians.
// A bounding box is only a cheap shortlist. The live interior ID from a
// verified point inside the same venue is required before any interaction.
struct Box {
    Point low,high;
    constexpr bool contains(Point p) const {
        return p.x>=low.x && p.x<=high.x && p.y>=low.y && p.y<=high.y &&
               p.z>=low.z && p.z<=high.z;
    }
};
struct Counter {
    Point at;
    float range, floorTolerance{1.15f};
};
// Venue survey. Surface coordinates are measured independently of the standing reference.
struct Fixture { std::string_view type; Pose surface; };
struct Room {
    Pose anchor;
    u32 key;
    float floorZ;
    std::span<const Fixture> fixtures{};
    std::optional<Box> interior{};
    constexpr Pose floor() const { return {{anchor.at.x,anchor.at.y,floorZ},anchor.yaw}; }
};
// Limits along the local axes of one bench. Do not hide people on the
// other side of a partition in a narrower club.
// A seat has one reference for the pair's tracks and an independent
// cushion surface for wrist targets. Preserve both through calibration.
struct Bench : Pose { float cushionZ{}; };
struct BoothSpace {
    float side=2.55f, behind=.80f, ahead=2.90f;
    // Standing positions during the invitation and the after-dance menu.
    float guestStand=.62f, playerStand=1.44f;
};
struct PoleZone {
    Box approach;
    // The single side-stage performer at Delights circles her pole.
    // Other platforms have adjacent markers and need a tighter radius.
    float reach=.74f;
    u64 show{};
};
struct StaffPost { u64 model; Counter position; };
struct Layout {
    Venue id;
    Box bounds;
    Point interiorSample;
    std::span<const Counter> counters;
    std::span<const Pose> poles;
    std::span<const Bench> booths;
    std::span<const Room> rooms;
    std::span<const u64> dancers;
    std::span<const u64> attendants;
    std::string_view deskKey,arrivalKey,clockInGroup;
    std::string_view guideKey="guide";
    BoothSpace boothSpace{};
    std::span<const Counter> poleEntrances{};
    std::span<const Box> indoorDecks{};
    std::span<const u64> localGuests{};
    std::span<const PoleZone> poleZones{};
    std::span<const u64> entranceDoors{};
    std::span<const StaffPost> staffPosts{};

    // Read a lock, not the swing angle. A closed leaf at rest may open
    // as soon as the player walks up to it. A missing record proves nothing.
    template<class ReadLock> constexpr Access access(ReadLock readLock) const {
        if (entranceDoors.empty()) return Access::Open;
        bool known=true;
        for (const auto door:entranceDoors) {
            const auto locked=readLock(door);
            if (!locked) known=false;
            else if (!*locked) return Access::Open;
        }
        return known?Access::Closed:Access::Unknown;
    }

    constexpr bool reception(Point p) const {
        for (const auto& c:counters) if (within(p,c.at,c.range,c.floorTolerance)) return true;
        return false;
    }
    constexpr bool dancer(u64 model) const {
        return std::find(dancers.begin(),dancers.end(),model)!=dancers.end();
    }
    constexpr bool attendant(u64 model,Point at) const {
        if (std::find(attendants.begin(),attendants.end(),model)==attendants.end()) return false;
        // A cashier can be behind glass outside the player's approach zone.
        // Some clubs use the very same model for their roaming security.
        for (const auto& post:staffPosts) if (post.model==model)
            return within(at,post.position.at,post.position.range,post.position.floorTolerance);
        return reception(at);
    }
    constexpr float reliefRange(Point spot) const {
        for (size_t i=0;i<poleZones.size();++i)
            if (distance2(poles[i].at,spot)<.01f) return poleZones[i].reach;
        return .74f;
    }
    constexpr bool atPole(Point p) const {
        for (auto pole:poles) if (within(p,pole.at,std::max(1.3f,reliefRange(pole.at)),.82f)) return true;
        return false;
    }
    constexpr bool poleAccess(Point p) const {
        if (poleEntrances.empty() || atPole(p)) return true;
        for (const auto& c:poleEntrances) if (within(p,c.at,c.range,c.floorTolerance)) return true;
        return false;
    }
    constexpr bool onDeck(Point p) const {
        for (const auto& box:indoorDecks) if (box.contains(p)) return true;
        return false;
    }
    constexpr bool contains(Point p,int interior,int reference,int coordinateInterior=0) const {
        if (!bounds.contains(p) || reference<=0) return false;
        if (interior) return interior==reference;
        // The Party Deck is enclosed, yet both patrons and the player can
        // report interior zero. Only accept its measured upper-floor volume.
        return onDeck(p) && coordinateInterior==reference;
    }
    constexpr bool localGuest(u64 model) const {
        return std::find(localGuests.begin(),localGuests.end(),model)!=localGuests.end();
    }
};

// Flow nodes (ED45730F etc.) are not condition hashes.
namespace flags {
constexpr u32 enteredThird = 0xB3156907, third = 0x35C1167E;
constexpr u32 fourth = 0x47B03A5C, fifth = 0x98175B29;
constexpr u32 met = 0xA78E2E2A, deal = 0xAD3E3F7C, boobie = 0x2009CAF1;
// rob_drive completion token, branch.md table C. Neither node 10BB0C98
// nor content E0B68A56 represents completion in _CONDITION_IS_ACTIVE.
constexpr u32 firstImpressions = 0x822B884A;
}
template<class Has> Story progress(Has has) {
    using namespace flags;
    return {has(enteredThird) || has(third) || has(fourth) || has(fifth),
            has(met),has(deal),has(boobie),has(firstImpressions)};
}
}
}
