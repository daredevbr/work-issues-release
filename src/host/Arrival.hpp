#pragma once
#include "host/Platform.hpp"
#include "core/Meeting.hpp"
#include "provider/Offer.hpp"

namespace wi::host {
// No authority to move a body or confirm service. This only identifies an
// old position read back while AE is performing its first transport.
class Arrival {
    struct Body { Point at{}; u32 room{}; };
    struct Pair { Body player{},guest{}; };
    Person player_{},guest_{};
    u64 generation_{},ticket_{};
    u32 selected_{},began_{};
    Pair before_{},landed_{};
    bool reached_{},waiting_{};
    static Body read(Person p) {
        return {position(p),invoke<u32>(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,ped(p))};
    }
    static bool previous(Body body,Body old,u32 room) {
        return (!body.room || body.room==old.room || body.room==room) &&
            within(body.at,old.at,.25f,.25f);
    }
public:
    static constexpr u32 transportMs=2000;
    enum class Result { Normal, Wait, Reject };

    void capture(Activity kind,const World& w,Person guest) {
        *this={};
        if (kind!=Activity::Private && kind!=Activity::Extra) return;
        generation_=w.generation;
        player_=w.player;
        guest_=guest;
        before_={read(player_),read(guest_)};
    }
    Result observe(const AeStatus& s,const World& w,Person guest,const club::Layout& site,
                   Activity kind,u32 now) {
        if (!player_) return Result::Normal;
        // Client::observe has already checked the request, ticket, connection
        // and generation. Never recycle the initial tolerance on a later step.
        if (!ticket_) ticket_=s.ticket;
        if (ticket_!=s.ticket || generation_!=w.generation || player_!=w.player ||
            guest_!=guest) return Result::Reject;
        if (s.stage==AE_PENDING) return selected_?Result::Reject:Result::Normal;
        const bool starting=s.stage==AE_STARTING && !(s.signals&AE_CONFIRMED) &&
                            !s.changes && !s.activeMs;
        if (!starting && !waiting_) { *this={}; return Result::Normal; }
        if (!s.placeId && !selected_ && starting) return Result::Normal;
        const bool seat=kind==Activity::Private;
        const u32 index=s.placeId&255u;
        const auto tag=(u32(site.id)<<16)|(u32(seat?AE_SEATED:AE_EXTRA)<<8);
        if (!index || s.placeId!=(tag|index) ||
            index>(seat?site.booths.size():site.rooms.size()) ||
            !same(player_) || !same(guest_)) return Result::Reject;
        if (s.placeId!=selected_) {
            if (!starting) return Result::Reject;
            // A replacement after a census starts at the previous *observed*
            // seat. Repeated polls or unvisited alternatives buy no time.
            if (reached_) before_=landed_;
            if (!selected_ || reached_) began_=now;
            reached_=false;
            selected_=s.placeId;
        }
        if (waiting_ && now-began_>transportMs) return Result::Reject;
        const auto i=index-1;
        const auto room=seat?(site.id==Venue::Hearts?meeting::boothRoom:0u):site.rooms[i].key;
        const Pose anchor=seat?static_cast<Pose>(site.booths[i]):site.rooms[i].anchor;
        const Pair current{read(player_),read(guest_)};
        auto atTarget=[&](Body b,Body old,bool lead) {
            if (b.room && room && b.room!=room && b.room!=old.room) return false;
            const float forward=seat?(lead?site.boothSpace.playerStand:site.boothSpace.guestStand)
                                    :(lead?.82f:0.f);
            if (within(b.at,offset(anchor,0,forward),.55f,.36f)) return true;
            if (previous(b,old,room)) return false;
            // Clip loading may already put both bodies on the seat or a
            // surface in this room before the first confirmed observation.
            if (seat && site.id==Venue::Hearts)
                return meeting::booth({b.at,meeting::boothRoom})==index;
            if (!seat && site.id==Venue::Hearts && room==meeting::sound.key)
                return meeting::inSound({b.at,room});
            return within(b.at,anchor.at,2.65f,1.35f);
        };
        const bool a=atTarget(current.player,before_.player,true);
        const bool b=atTarget(current.guest,before_.guest,false);
        if (a && b) {
            landed_=current;
            reached_=true;
            waiting_=false;
            if (!starting) *this={};
            return Result::Normal;
        }
        if (!starting || now-began_>=transportMs ||
            (!a && !previous(current.player,before_.player,room)) ||
            (!b && !previous(current.guest,before_.guest,room))) return Result::Reject;
        reached_=false;
        waiting_=true;
        return Result::Wait;
    }
};
}
