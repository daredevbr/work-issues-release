#include "provider/Client.hpp"
#include "content/Clubs.hpp"
#include "content/Wardrobe.hpp"
#include <algorithm>
#include <limits>

namespace wi::provider {
namespace {
bool complete(const AeRuntime& t) {
    return t.major==AE_RUNTIME_MAJOR && t.size>=sizeof(t) && t.version==AE_RUNTIME_VERSION &&
           t.probe && t.open && t.close && t.start && t.poll && t.command && t.occupants &&
           t.wardrobe && t.read && t.prepare && t.apply && t.dance;
}
template<class T> void add(std::vector<T>& xs,T x) {
    if (x && std::find(xs.begin(),xs.end(),x)==xs.end()) xs.push_back(x);
}
}
bool Client::setupWardrobe() {
    std::vector<u64> donors;
    // The two compatibility pieces can still occur in a saved work outfit.
    std::vector<u32> items{0x4A3A9B7B,0x035822C8};
    add(donors,club::delights::headliner);
    for (const auto& venue:club::layouts) {
        for (auto model:venue.dancers) add(donors,model);
        for (const auto& look:wardrobe::collection(venue.id)) {
            for (u32 item:{look.top,look.bottom,look.shoes,look.overlay,look.necklace}) add(items,item);
        }
    }
    if (donors.size()>AE_MAX_DONORS || items.size()>AE_MAX_ITEMS) return false;
    return api_.wardrobe(handle_,donors.data(),u32(donors.size()),items.data(),u32(items.size()))==AE2_OK;
}
void Client::resetBinding(bool close) {
    // A module may have disappeared. Never call through an unmapped table.
    phone_.detach(close);
    if (close && handle_ && api_.close) api_.close(handle_);
    handle_=generation_=ticket_=activeRequest_=elapsed_=seen_=0;
    player_=guest_={};
    kind_=stage_=0;
    registered_=cancelled_=false;
}
void Client::disconnect() {
    resetBinding(true);
    entry_=nullptr;
    api_={};
    state_=Connection::Absent;
}
Connection Client::refresh(AeRuntimeEntry entry,u64 generation) {
    if (entry_!=entry) {
        resetBinding(false);
        api_={};
        entry_=entry;
    }
    if (!entry) return state_=Connection::Absent;
    if (!api_.probe) {
        AeRuntime next{};
        if (entry(AE_RUNTIME_MAJOR,sizeof(next),&next)!=AE2_OK || !complete(next))
            return state_=Connection::Incompatible;
        api_=next;
    }
    if (handle_ && generation_!=generation) resetBinding(true);
    AeHost host{};
    host.size=sizeof(host);
    const auto rc=api_.probe(&host);
    // On a module conflict the provider deliberately withholds its generation.
    // Inspect that result before the usual wait for save_data_get.
    if (rc==AE2_CONFLICT || (rc==AE2_OK && host.state==AE2_CONFLICT)) {
        if (handle_) resetBinding(true);
        return state_=Connection::Conflict;
    }
    if (rc==AE2_INVALID || rc==AE2_UNSUPPORTED) {
        if (handle_) resetBinding(true);
        return state_=Connection::Incompatible;
    }
    if (rc!=AE2_OK || !generation || host.generation!=generation || host.state==AE2_LOADING) {
        if (handle_) resetBinding(true);
        return state_=Connection::Loading;
    }
    if (host.size<sizeof(host) || host.version!=api_.version ||
        (host.capabilities & AE_CAP_ALL)!=AE_CAP_ALL || host.leaseMs!=AE_LEASE_MS) {
        resetBinding(true);
        return state_=Connection::Incompatible;
    }
    if (host.state!=AE2_OK && host.state!=AE2_BUSY) {
        resetBinding(true);
        return state_=Connection::Loading;
    }
    if (!handle_) {
        if (host.state==AE2_BUSY) return state_=Connection::Busy;
        u64 next{};
        int result=api_.open(generation,&next);
        if (result!=AE2_OK || !next)
            return state_=result==AE2_BUSY ? Connection::Busy : Connection::Loading;
        handle_=next;
        generation_=generation;
    }
    if (!ticket_) {
        AeStatus idle{};
        auto result=api_.poll(handle_,0,&idle);
        if (result!=AE2_OK && result!=AE2_BUSY) {
            resetBinding(true);
            return state_=Connection::Loading;
        }
        if (host.state==AE2_BUSY || result==AE2_BUSY) return state_=Connection::Busy;
        if (!registered_) registered_=setupWardrobe();
        if (!registered_) return state_=Connection::Loading;
    }
    return state_=ticket_ ? Connection::Busy : Connection::Ready;
}
int Client::start(AeRequest req,AeLanguage language) {
    if (!registered_ || (!idle() && !held())) return AE2_BUSY;
    if (held() && (!sameActor(player_,req.player) || !sameActor(guest_,req.guest) || cancelled_))
        return AE2_CONFLICT;
    if (serial_==std::numeric_limits<u64>::max()) return AE2_FAILED;
    if (language!=AE_LANG_AUTO && language!=AE_LANG_PT && language!=AE_LANG_EN) return AE2_INVALID;
    req.size=sizeof(AeLocalizedRequest);
    req.requestId=++serial_;
    req.generation=generation_;
    req.reuseTicket=held()?ticket_:0;
    u64 next{};
    const AeLocalizedRequest localized{req,u32(language),0};
    const auto rc=api_.start(handle_,&localized.request,&next);
    if (rc!=AE2_OK) {
        // A rejected repeat must leave the previous held receipt intact.
        return rc;
    }
    if (!next || next==ticket_) {
        resetBinding(true);
        state_=Connection::Loading;
        return AE2_FAILED;
    }
    activeRequest_=req.requestId;
    ticket_=next;
    kind_=req.kind;
    player_=req.player;
    guest_=req.guest;
    stage_=AE_PENDING;
    elapsed_=seen_=0;
    cancelled_=false;
    state_=Connection::Busy;
    return AE2_OK;
}
std::optional<Sample> Client::observe() {
    if (!ticket_) return {};
    AeStatus s{};
    if (api_.poll(handle_,ticket_,&s)!=AE2_OK || s.ticket!=ticket_ ||
        s.generation!=generation_ || s.requestId!=activeRequest_ || s.activeMs<seen_ ||
        s.activeMs-elapsed_>AE_LEASE_MS || s.stage==AE_MISSING || s.stage>AE_HELD ||
        (s.stage==AE_HELD && kind_!=AE_SEATED) ||
        (stage_==AE_HELD && (s.stage==AE_PLAYING || s.stage==AE_PENDING || s.stage==AE_STARTING))) {
        resetBinding(true);
        state_=Connection::Loading;
        return {};
    }
    Sample sample{s,0};
    if (!cancelled_ && sample.confirmed() &&
        (s.stage==AE_PLAYING || s.stage==AE_HELD || s.stage==AE_FINISHED)) {
        // Closing may already contain the last confirmed slice, before a
        // successful final receipt. Never lose that slice or count it twice.
        sample.elapsed=u32(s.activeMs-elapsed_);
        elapsed_=s.activeMs;
    }
    seen_=s.activeMs;
    stage_=s.stage;
    if (sample.terminal()) {
        if (cancelled_) {
            sample.status.stage=AE_INTERRUPTED;
            sample.status.reason=AE_CANCELLED;
        }
        ticket_=activeRequest_=0;
        stage_=kind_=0;
        cancelled_=false;
        // Only a fresh probe permits a new start after returning control.
    }
    return sample;
}
bool Client::command(AeCommand command) {
    if (!ticket_) return false;
    if (command==AE_COMPLETE_GESTURE && (cancelled_ || stage_!=AE_PLAYING ||
        (kind_!=AE_HUG && kind_!=AE_KISS))) return false;
    if (command==AE_RELEASE && !held()) return false;
    if (command==AE_NEXT && (cancelled_ || stage_!=AE_PLAYING ||
        (kind_!=AE_POLE && kind_!=AE_FLOOR && kind_!=AE_SEATED))) return false;
    if (command==AE_CANCEL || command==AE_ABANDON || command==AE_RELEASE) cancelled_=true;
    return api_.command(handle_,ticket_,command)==AE2_OK;
}
bool Client::occupants(std::span<const AeActor> allowed) const {
    return ticket_ && allowed.size()<=AE_MAX_OCCUPANTS &&
           api_.occupants(handle_,ticket_,allowed.data(),u32(allowed.size()))==AE2_OK;
}
bool Client::dancing(Person player) const {
    u32 playing{};
    return idle() && player && api_.dance(handle_,actor(player),&playing)==AE2_OK && playing==1;
}
std::optional<std::vector<Piece>> Client::read(Person player) const {
    if (!registered_ || !player) return {};
    std::array<AePiece,AE_MAX_PIECES> out{};
    int count=api_.read(handle_,actor(player),out.data(),u32(out.size()));
    if (count<0 || count>int(out.size())) return {};
    std::vector<Piece> result;
    for (int i=0;i<count;++i) {
        const auto& p=out[i];
        if (!u32(p.key) || !p.variant || !p.category) return {};
        result.push_back({p.key,p.variant,p.category});
    }
    return result;
}
int Client::prepare(Piece& part) const {
    if (!registered_ || !part.item()) return -1;
    auto query=piece(part);
    const auto state=api_.prepare(handle_,&query);
    if ((state!=1 && state!=0) || u32(query.key)!=part.item() ||
        (state==1 && !query.variant) || (part.variant && (query.key!=part.key ||
        query.variant!=part.variant || query.category!=part.category))) return -1;
    part={query.key,query.variant,query.category};
    return state;
}
int Client::apply(Person who,std::span<const Piece> expected,std::span<const Piece> wear,
                  std::span<const u32> remove) const {
    if (!registered_ || !who || expected.empty() || expected.size()>maxPieces ||
        wear.size()>maxPieces || remove.size()>maxPieces) return AE2_INVALID;
    std::vector<AePiece> before,after;
    for (auto p:expected) {
        if (!p.item() || !p.variant || !p.category) return AE2_INVALID;
        before.push_back(piece(p));
    }
    for (auto p:wear) {
        // Resolving a registered work item does not give it a category. The
        // provider checks the registration before equipping such pieces.
        if (!p.item() || !p.variant) return AE2_INVALID;
        after.push_back(piece(p));
    }
    if (std::find(remove.begin(),remove.end(),0u)!=remove.end()) return AE2_INVALID;
    const AeOutfit change{u32(before.size()),u32(after.size()),u32(remove.size()),0,
                          before.data(),after.data(),remove.data()};
    return api_.apply(handle_,actor(who),&change);
}
}
