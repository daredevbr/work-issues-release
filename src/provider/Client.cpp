#include "provider/Client.hpp"
#include "core/Meeting.hpp"
#include "content/Clubs.hpp"
#include "content/Wardrobe.hpp"
#include <algorithm>
#include <limits>

namespace wi::provider {
bool eligibleOccupant(AeActor who,AeActor player,AeActor guest) {
    // One cell can be zero. Both cells still participate in every comparison.
    return (who.a || who.b) && who.model && who.model!=meeting::model &&
           who.model!=club::delights::headliner && !sameReference(who,player) && !sameReference(who,guest);
}
namespace {
bool validCensus(const AeActor* list,size_t count,AeActor player,AeActor guest) {
    if (count>AE_MAX_OCCUPANTS || (count && !list)) return false;
    for (size_t i=0;i<count;++i) {
        if (!eligibleOccupant(list[i],player,guest)) return false;
        for (size_t j=0;j<i;++j) if (sameReference(list[i],list[j])) return false;
    }
    return true;
}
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
    frameStatus_.reset();
    phone_.detach(close);
    if (close && handle_ && api_.close) api_.close(handle_);
    handle_=generation_=ticket_=activeRequest_=elapsed_=seen_=0;
    player_=guest_={};
    kind_=stage_=pairPlace_=0;
    missionTicket_=false;
    registered_=cancelled_=pairSupport_=false;
}
void Client::disconnect() {
    resetBinding(true);
    entry_=nullptr;
    api_={};
    state_=Connection::Absent;
}
Connection Client::refresh(AeRuntimeEntry entry,u64 generation) {
    frameStatus_.reset();
    pairSupport_=false;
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
    if (ticket_) {
        // Renew as soon as module, host, session and save are known. A long
        // world scan must not delay the heartbeat. Consume this same sample
        // only after the controller validates the current actors and state.
        frameStatus_=pollStatus();
        if (!frameStatus_) return state_;
    } else {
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
#ifdef WI_HAS_PAIR_DANCE
    pairSupport_=(host.capabilities & AE_PAIR_DANCE_REQUIRED)==AE_PAIR_DANCE_REQUIRED;
#endif
    return state_=ticket_ ? Connection::Busy : Connection::Ready;
}
int Client::start(AeRequest req,AeLanguage language,u32 mission) {
    if (!registered_ || (!idle() && !held())) return AE2_BUSY;
    if (missionTicket_ || (mission && (held() || req.reuseTicket))) return AE2_CONFLICT;
    if (mission) {
        if ((mission!=AE_WI_TRIAL && mission!=AE_WI_REVIEW) ||
            (req.kind!=AE_EXTRA && !(req.kind==AE_SEATED && mission==AE_WI_TRIAL)) ||
            !req.places || !req.placeCount ||
            !req.player.model || !(req.player.a || req.player.b) || !(req.guest.a || req.guest.b) ||
            req.guest.model!=meeting::model || req.player.model==meeting::model ||
            sameReference(req.player,req.guest)) return AE2_INVALID;
        if (req.occupants || req.occupantCount) {
            if (req.kind!=AE_SEATED || !req.occupantCount ||
                !validCensus(req.occupants,req.occupantCount,req.player,req.guest)) return AE2_INVALID;
        }
        if (req.kind==AE_EXTRA ? (req.placeCount!=1 || req.places->roomKey!=meeting::sound.key) :
                                req.placeCount>meeting::site.booths.size()) return AE2_INVALID;
        for (u32 i=0;i<req.placeCount;++i) {
            if ((req.places[i].id>>16)!=u32(Venue::Hearts)) return AE2_INVALID;
        }
    } else if (req.guest.model==meeting::model) return AE2_INVALID;
    u32 pairPlace{};
#ifdef WI_HAS_PAIR_DANCE
    if (req.kind==AE_PAIR_DANCE) {
        if (!supportsPair()) return AE2_UNSUPPORTED;
        if (held() || req.reuseTicket) return AE2_CONFLICT;
        if (req.placeCount!=1 || !req.places || !req.places->id || !req.places->roomKey ||
            req.places->bounded!=1 || req.places->surfaceCount || req.holdAfterMs ||
            req.occupantCount || req.occupants || req.stepCount || req.steps) return AE2_INVALID;
        pairPlace=req.places->id;
    }
#endif
    if (held() && (!sameActor(player_,req.player) || !sameActor(guest_,req.guest) || cancelled_))
        return AE2_CONFLICT;
    if (serial_==std::numeric_limits<u64>::max()) return AE2_FAILED;
    if (language!=AE_LANG_AUTO && language!=AE_LANG_PT && language!=AE_LANG_EN) return AE2_INVALID;
    req.size=mission?sizeof(AeMissionRequest):sizeof(AeLocalizedRequest);
    req.requestId=++serial_;
    req.generation=generation_;
    req.reuseTicket=held()?ticket_:0;
    u64 next{};
    const AeMissionRequest extended{{req,u32(language),0},mission,0};
    const auto rc=api_.start(handle_,&extended.localized.request,&next);
    if (rc!=AE2_OK) {
        // A rejected repeat must leave the previous held receipt intact.
        return rc;
    }
    if (!next || next==ticket_) {
        resetBinding(true);
        state_=Connection::Loading;
        return AE2_FAILED;
    }
    frameStatus_.reset();
    missionTicket_=mission!=0;
    activeRequest_=req.requestId;
    ticket_=next;
    kind_=req.kind;
    pairPlace_=pairPlace;
    player_=req.player;
    guest_=req.guest;
    stage_=AE_PENDING;
    elapsed_=seen_=0;
    cancelled_=false;
    state_=Connection::Busy;
    return AE2_OK;
}
std::optional<AeStatus> Client::pollStatus() {
    if (!ticket_) return {};
    AeStatus s{};
    if (api_.poll(handle_,ticket_,&s)!=AE2_OK || s.ticket!=ticket_ ||
        s.generation!=generation_ || s.requestId!=activeRequest_ || s.activeMs<seen_ ||
        s.activeMs-elapsed_>AE_LEASE_MS || s.stage==AE_MISSING || s.stage>AE_HELD ||
        (pairPlace_ && s.stage!=AE_INTERRUPTED &&
         (s.placeId || s.stage==AE_PLAYING || s.stage==AE_FINISHED) && s.placeId!=pairPlace_) ||
        (s.stage==AE_HELD && kind_!=AE_SEATED) ||
        (stage_==AE_HELD && (s.stage==AE_PLAYING || s.stage==AE_PENDING || s.stage==AE_STARTING))) {
        resetBinding(true);
        state_=Connection::Loading;
        return {};
    }
    seen_=s.activeMs;
    return s;
}
std::optional<AeStatus> Client::takeStatus() {
    if (!frameStatus_) return pollStatus();
    const auto status=frameStatus_;
    frameStatus_.reset();
    return status;
}
bool Client::renew() {
    // poll() is non-consuming. Keep the current request alive, but do not
    // accept a command, settle a terminal or advance any WI clock in a menu.
    const auto s=takeStatus();
    if (!s) return false;
    if (s->stage==AE_INTERRUPTED && !cancelled_) {
        ticket_=activeRequest_=0;
        stage_=kind_=pairPlace_=0;
        missionTicket_=false;
        return false;
    }
    return true;
}
std::optional<Sample> Client::observe() {
    const auto status=takeStatus();
    if (!status) return {};
    const auto& s=*status;
    Sample sample{s,0,s.stage,s.reason};
    const bool validPair=!pairPlace_ || (s.stage==AE_PLAYING && (s.signals&AE_FOCUSED)) ||
                         (s.stage==AE_FINISHED && sample.voluntary());
    if (!cancelled_ && validPair && sample.confirmed() &&
        (s.stage==AE_PLAYING || s.stage==AE_HELD || s.stage==AE_FINISHED)) {
        // Closing may already contain the last confirmed slice, before a
        // successful final receipt. Never lose that slice or count it twice.
        sample.elapsed=u32(s.activeMs-elapsed_);
        elapsed_=s.activeMs;
    }
    stage_=s.stage;
    if (sample.terminal()) {
        if (cancelled_ && missionTicket_) {
            // A held audition advances only on AE's own acknowledgement
            // of RELEASE. Preserve ACTOR_LOST, RESTORE_FAILED, etc. instead
            // of manufacturing a successful cancellation from any terminal.
            if (s.stage!=AE_INTERRUPTED) {
                sample.status.stage=AE_INTERRUPTED;
                sample.status.reason=AE_RESTORE_FAILED;
            }
        } else if (cancelled_) {
            sample.status.stage=AE_INTERRUPTED;
            sample.status.reason=AE_CANCELLED;
        }
        ticket_=activeRequest_=0;
        stage_=kind_=pairPlace_=0;
        missionTicket_=false;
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
    frameStatus_.reset();
    return api_.command(handle_,ticket_,command)==AE2_OK;
}
bool Client::occupants(std::span<const AeActor> allowed) const {
    if (!ticket_ || pairPlace_ || allowed.size()>AE_MAX_OCCUPANTS) return false;
    // Only the trial can hold a seated mission ticket. An empty update
    // revokes all earlier permissions as the booth population changes.
    if (missionTicket_ && (kind_!=AE_SEATED || cancelled_ ||
        !validCensus(allowed.data(),allowed.size(),player_,guest_))) return false;
    return api_.occupants(handle_,ticket_,allowed.empty()?nullptr:allowed.data(),u32(allowed.size()))==AE2_OK;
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
// A filtered inventory of zero garments is a valid expected state. Keep
// this exception out of ordinary apply(), including stage and layer changes.
int Client::restoreEmpty(Person who,const Save& snapshot) const {
    if (!registered_ || !idle() || !who || !snapshot.invited() || !snapshot.recovering() ||
        snapshot.model!=who.model || snapshot.street.empty() || encode(snapshot).empty() ||
        wardrobe::workTop(snapshot.street)) return AE2_INVALID;
    std::vector<AePiece> civil;
    for (const auto& p:snapshot.street) civil.push_back(piece(p));
    const AeOutfit add{0,u32(civil.size()),0,0,nullptr,civil.data(),nullptr};
    // AE compares another live read against count=0 before any write.
    return api_.apply(handle_,actor(who),&add);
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
