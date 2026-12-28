#pragma once
#include "content/clubs/Hearts.hpp"
#include "core/Timing.hpp"
#include <algorithm>
#include <numbers>
#include <string>
#include <string_view>

namespace wi::meeting {
// VISE v1.1.0 plugins/vise-menu/src/ped_catalog_data.hpp, cs_boobie_ike.
inline constexpr u64 model=0x1AC332332A7E7C3Full;
// docs/knowledge/CLUBE.md, measured on the entities, not by coordinate.
inline constexpr u32 boothRoom=0x5C0724B2u;
inline constexpr auto& sound=club::hearts::rooms.front();
inline constexpr auto site=[] {
    auto jack=club::hearts::layout;
    jack.rooms=jack.rooms.first(1); // no vestibule, even on a late obstruction
    return jack;
}();
static_assert(sound.key==0x549F8A76u);
// Count UTF-8 code points, including the speaker name displayed on screen.
constexpr u32 speechMs(std::string_view subtitle) {
    u32 count{};
    for (unsigned char c:subtitle)
        if ((c&0xc0)!=0x80 && ++count==100) return 5000;
    return count<=64?3200:count*50;
}

// One hint per confirmed step. The caller checks the ticket and location
// and advances the work clock first. Only the provider owns scene input.
struct Tutorial {
    enum class Stage { Starting, Playing, Ready };
    Stage stage{};
    std::string_view cue(Activity kind,bool confirmed,bool ready) {
        if (!confirmed || (kind!=Activity::Private && kind!=Activity::Extra) ||
            stage==Stage::Ready || (!ready && stage==Stage::Playing)) return {};
        stage=ready?Stage::Ready:Stage::Playing;
        if (kind==Activity::Private) return ready?"lap_ready":"lap_play";
        return ready?"extra_ready":"extra_wait";
    }
};
inline constexpr u32 streamMs=technical::streamMs;
constexpr bool expired(u32 begin,u32 now) { return now-begin>=streamMs; }

// Only the provider's confirmed service time can change the display. Round
// up so a single missing millisecond never looks like permission to leave.
constexpr u32 secondsLeft(u32 minimum,u32 confirmed) {
    return confirmed<minimum ? 1+(minimum-confirmed-1)/1000 : 0;
}
inline std::string countdown(u32 seconds) {
    return std::to_string(seconds/60)+(seconds%60<10?":0":":")+std::to_string(seconds%60);
}

// Read back from the actor itself after the asynchronous creation. A live
// entity and even IS_PED_READY_TO_RENDER can both be true while it is hidden.
struct Appearance {
    bool ready{},visible{};
    int alpha{};
    constexpr bool present() const { return ready && visible && alpha==255; }
    constexpr bool canIntroduce(u32 outfit,int worn) const {
        return present() && (outfit || worn>0);
    }
};

inline bool eligible(const World& w,const Settings& cfg) {
    // Both the first audition and later reviews are independent of shift limits.
    return w.generation && w.eligible(cfg) && w.venue==Venue::Hearts && w.openForWork() &&
           !(cfg.blockWithJason && w.jasonInside);
}

struct Binding {
    u64 generation{};
    Person player{},actor{};
    constexpr bool canRemove(u64 current,Person actual,bool owned) const {
        return current && current==generation && actor && actor.model==model && actor==actual &&
               (player.a!=actor.a || player.b!=actor.b) && owned;
    }
    constexpr bool matches(const World& w,Person actual,bool owned) const {
        return w.readable && w.player && w.player==player && canRemove(w.generation,actual,owned);
    }
    constexpr bool canRestore(const World& w,Person current) const {
        // Only for cancelling an existing AE ticket. AE revalidates each
        // participant independently. Never use this to advance an activity.
        return generation && w.readable && w.generation==generation &&
               w.lucia && player && player==w.player && player==current;
    }
};

struct Place { Point at{}; u32 room{}; };
inline bool inSound(Place p) {
    if (p.room!=sound.key) return false;
    if (within(p.at,sound.anchor.at,2.65f,1.35f)) return true;
    for (const auto& fixture:sound.fixtures) {
        auto spot=fixture.surface.at;
        spot.z=sound.anchor.at.z;
        if (within(p.at,spot,1.25f,1.35f)) return true;
    }
    return false;
}
// VISE v1.1.0 core/src/tracked_spawn.cpp:860-875 supplies true in
// _CREATE_PED_OUTFIT_VARIANT cell 10. The game adds the model's standing
// height itself (docs/re-deep/ped-spawning-population-1.0.2.1.md:99-104).
inline std::optional<Pose> spawnOrigin(int interior,int target,float z,bool floorConfirmed) {
    if (interior<=0 || interior!=target || !floorConfirmed || !std::isfinite(z)) return {};
    auto origin=sound.floor();
    origin.at.z=z;
    // VISE 1.1.0 sdk/include/vise_builtins.hpp:284-291 takes radians.
    // Turn only the temporary guest, preserving the room's scene anchor.
    origin.yaw+=std::numbers::pi_v<float>;
    return origin;
}
inline bool landed(Place actor,bool falling,bool airborne) {
    return !falling && !airborne && inSound(actor) &&
           std::abs(actor.at.z-sound.anchor.at.z)<=.25f;
}
// The walk heads towards the surveyed anteroom, not a guessed doorway.
// Retirement waits for a real room change and displacement from the set.
inline constexpr u32 walkMs=15000;
inline bool leftSound(Place p) {
    return p.room && p.room!=0xffffffffu && p.room!=sound.key &&
           site.bounds.contains(p.at) && !inSound({p.at,sound.key});
}
inline bool retire(Place p,u32 begin,u32 now) {
    return leftSound(p) || now-begin>=walkMs;
}

// Same local axes as the surveyed booths. The room key is shared with
// the stage, so it is insufficient to prove that the pair reached a booth.
inline u32 booth(Place p) {
    if (p.room!=boothRoom) return 0;
    const auto& box=site.boothSpace;
    u32 index=0;
    for (const auto& seat:site.booths) {
        ++index;
        const float dx=p.at.x-seat.at.x,dy=p.at.y-seat.at.y;
        const float c=std::cos(seat.yaw),s=std::sin(seat.yaw);
        const float forward=-dx*s+dy*c;
        if (std::abs(p.at.z-seat.at.z)<=1.20f && std::abs(dx*c+dy*s)<=box.side &&
            forward>=-box.behind && forward<=box.ahead) return index;
    }
    return 0;
}

inline bool canSpawn(Place player) {
    // Eligibility already establishes the live Jack interior. Keep a save
    // loaded in either booth free of reservations for explicit recovery.
    if (!site.bounds.contains(player.at) || booth({player.at,boothRoom})) return false;
    const bool atDoor=inSound({player.at,sound.key});
    if (atDoor!=(player.room==sound.key)) return false;
    return !within(player.at,sound.anchor.at,.85f);
}

inline u32 recoveryBooth(const World& w,const Settings& cfg,Place player,bool busy) {
    return !busy && eligible(w,cfg) ? booth(player) : 0;
}

constexpr bool listed(Person who,Person permitted,Person player,Person actor) {
    // Either cell may be zero. Person still compares both cells and the model.
    return actor && player && who && who==permitted && who.model!=model &&
           (who.a!=player.a || who.b!=player.b) && (who.a!=actor.a || who.b!=actor.b);
}

inline bool blocks(Person who,Place other,Person mine,u32 occupiedBooth,bool allowed=false) {
    if (!who) return true;
    if (who==mine) return false;
    if ((who.a==mine.a && who.b==mine.b) || who.model==model ||
        other.room==sound.key || !std::isfinite(other.at.x) ||
        !std::isfinite(other.at.y) || !std::isfinite(other.at.z)) return true;
    // A conflicting room assignment near an anchor cannot prove vacancy.
    if (inSound({other.at,sound.key})) return true;
    if (!occupiedBooth || booth({other.at,boothRoom})!=occupiedBooth) return false;
    // Only the provider-authorized third party in this actual booth may yield.
    return !allowed || other.room!=boothRoom;
}

struct TransferPoint {
    Place where;
    int interior{},coordinateInterior{};
    // A coordinate can belong to an overlapping volume at a sofa. Only
    // consult it when the entity has no interior, and never to prove arrival.
    int reportedInterior() const { return interior ? interior : coordinateInterior; }
};

// Only while ending a seated audition. Position and portal updates can
// reach the two peds in different frames. A stale room is evidence for
// waiting only, and neither another booth nor the corridor is an endpoint.
enum class Leg { Invalid, Missing, Booth, Updating, Room };
inline Leg returnLeg(TransferPoint p,int jack,u32 seat) {
    const auto at=p.where.at;
    if (!seat || seat>site.booths.size() ||
        !std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z)) return Leg::Invalid;
    if (jack>0 && p.reportedInterior() && p.reportedInterior()!=jack) return Leg::Invalid;
    // An all-zero root during clip teardown proves neither endpoint.
    if (!at.x && !at.y && !at.z) return Leg::Missing;
    if (!site.bounds.contains(at)) return Leg::Invalid;
    const auto atSeat=booth({at,boothRoom});
    if (atSeat && atSeat!=seat) return Leg::Invalid;
    const bool live=jack>0 && p.interior==jack;
    if (atSeat) return live && p.where.room==boothRoom ? Leg::Booth : Leg::Updating;
    if (inSound({at,sound.key})) return live && p.where.room==sound.key ? Leg::Room : Leg::Updating;

    // Only wait along this booth's transfer. Never authorize an action from
    // the interpolation, a portal update or an unmeasured interior.
    const auto& from=site.booths[seat-1].at;
    const auto& to=sound.anchor.at;
    const auto dx=to.x-from.x,dy=to.y-from.y;
    const auto t=std::clamp(((at.x-from.x)*dx+(at.y-from.y)*dy)/(dx*dx+dy*dy),0.f,1.f);
    const Point between{from.x+t*dx,from.y+t*dy,from.z+t*(to.z-from.z)};
    return within(at,between,2.65f,1.35f)?Leg::Updating:Leg::Invalid;
}

struct ReturnFrame {
    Leg player=Leg::Invalid, guest=Leg::Invalid;
    bool blocked{};
    std::string_view veto{};
    bool valid() const { return player!=Leg::Invalid && guest!=Leg::Invalid; }
    bool together() const { return !blocked && player==Leg::Room && guest==Leg::Room; }
};

struct ReturnTrip {
    u32 placeId{},elapsed{};
    std::optional<u32> playerAt,guestAt;
    // Before RELEASE, the two clips can already be winding down. A first
    // HELD sample may contain the last confirmed slice while the booth is
    // still streaming. Keep it provisional until the same hold is verified.
    bool windingDown{};
    std::optional<u32> heldSlice,leadGap;
    u64 heldMs{};
    bool closing{},unverified{},moved{};
    Point origin{};
    u32 seat() const { return placeId&255; }
    bool mayMove(ReturnFrame frame) const {
        return unverified && !moved && !frame.blocked && frame.player==Leg::Room && frame.guest==Leg::Booth;
    }
    bool observe(ReturnFrame frame,u32 dt,u32 limit) {
        if (!placeId || !frame.valid()) return false;
        if (elapsed>limit || dt>limit-elapsed) { elapsed=limit;return false; }
        elapsed+=dt;
        // First confirmed room times are diagnostic. Never combine stale
        // positions from different frames to authorize the next service.
        if (frame.player==Leg::Room && !playerAt) playerAt=elapsed;
        if (frame.guest==Leg::Room && !guestAt) guestAt=elapsed;
        return true;
    }
};

// Both positions must be an exact endpoint. The coordinate fallback can
// support waiting for the missing entity interior, never grant entry.
inline bool awaitingInterior(TransferPoint player,TransferPoint actor,int jack) {
    if (jack<=0 || player.reportedInterior()!=jack || actor.reportedInterior()!=jack ||
        (player.interior && actor.interior && player.where.room && actor.where.room)) return false;
    const u32 seat=booth({player.where.at,boothRoom});
    if (seat) {
        if (booth({actor.where.at,boothRoom})!=seat) return false;
    } else if (!inSound({player.where.at,sound.key}) || !inSound({actor.where.at,sound.key}))
        return false;
    const auto key=seat?boothRoom:sound.key;
    return (!player.where.room || player.where.room==key) &&
           (!actor.where.room || actor.where.room==key);
}
inline u32 destination(Place p,Activity kind) {
    if (kind==Activity::Private) return booth(p);
    return kind==Activity::Extra && inSound(p) ? 1u : 0u;
}
inline bool pair(Place player,Place actor,Activity kind,bool atDestination) {
    const bool room=inSound(player) && inSound(actor);
    if (kind==Activity::None) return room && within(player.at,actor.at,2.4f);
    if (kind!=Activity::Private && kind!=Activity::Extra) return false;
    const auto seat=booth(player);
    const bool seated=seat && booth(actor)==seat;
    if (atDestination) return kind==Activity::Private ? seated : room;
    if (room || seated) return true;
    // During AE's private transfer a room key can lag behind the positions.
    // Never use this exception to authorize dialogue, play, payment or an
    // unrelated location. Both roots must already be at the same endpoint.
    const auto known=[](u32 key) { return !key || key==sound.key || key==boothRoom; };
    if (kind!=Activity::Private || !known(player.room) || !known(actor.room)) return false;
    const auto movingSeat=booth({player.at,boothRoom});
    return (movingSeat && movingSeat==booth({actor.at,boothRoom})) ||
           (inSound({player.at,sound.key}) && inSound({actor.at,sound.key}));
}
}
