#include "host/Meeting.hpp"
#include "core/Appointment.hpp"

namespace wi::host {
namespace {
// VISE v1.1.0 sdk/include/vise_builtins.hpp:208-212,284-344. Use the
// packaged ViceHook bridge, which returns all three cells from _CREATE_RESULT
// (core/src/tracked_spawn.cpp:1075-1103). Never search by model for adoption.
constexpr u64 createPed=0x5649534554525031ull;
constexpr u64 getResult=0x5649534554525231ull;
constexpr u64 releaseId=0x5649534554525831ull;
struct Result {
    u64 state{},a{},b{};
    Person actor() const { return state==2 ? identity({a,b}) : Person{}; }
};
static_assert(sizeof(Result)==3*sizeof(u64));
bool supported() {
    for (auto id:{createPed,getResult,releaseId,n::STREAMING::REQUEST_MODEL,
            n::STREAMING::HAS_MODEL_LOADED,n::STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED,
            n::STREAMING::REQUEST_COLLISION_AT_COORD,n::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,
            n::INTERIOR::GET_INTERIOR_FROM_ENTITY,n::INTERIOR::GET_INTERIOR_AT_COORDS,
            n::PED::IS_PED_FALLING,n::ENTITY::IS_ENTITY_IN_AIR,
            n::PED::DELETE_PED,n::PED::GET_PED_NEARBY_PEDS,n::PED::IS_PED_READY_TO_RENDER,
            n::PED::IS_PED_A_PLAYER,n::PED::IS_PED_ON_FOOT,n::PED::IS_PED_MALE,
            n::PED::_GET_EQUIPPED_OUTFIT_FOR_PED,n::PED::IS_PED_USING_ANY_SCENARIO,
            n::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,n::TASK::TASK_STAND_STILL,
            n::TASK::TASK_GO_TO_COORD_ANY_MEANS,n::ENTITY::SET_ENTITY_VISIBLE,
            n::ENTITY::SET_ENTITY_ALPHA,n::ENTITY::IS_ENTITY_VISIBLE,n::ENTITY::GET_ENTITY_ALPHA,
            n::PLAYER::_GET_PARTNER_PED,n::PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX,
            n::ENTITY::DOES_ENTITY_BELONG_TO_THIS_SCRIPT,n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,
            n::ENTITY::SET_ENTITY_AS_MISSION_ENTITY,n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY})
        if (!nativeExists(id)) return false;
    const auto entry=club::lookup(meeting::model);
    return entry && std::string_view(entry->name)=="cs_boobie_ike";
}
meeting::Place where(Person who) {
    return {position(who),invoke<u32>(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,ped(who))};
}
std::optional<Pose> soundFloor(Person player,Point at=meeting::sound.anchor.at) {
    const auto origin=vector(at);
    const int interior=invoke<int>(n::INTERIOR::GET_INTERIOR_FROM_ENTITY,ped(player));
    const int target=invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,origin);
    alignas(16) float z[4]{};
    alignas(16) Vector3 normal{};
    const bool measured=invoke<bool>(n::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,origin,z,&normal);
    return meeting::spawnOrigin(interior,target,z[0],measured && meeting::safeFloor(z[0],normal.z));
}
// VISE v1.1.0 docs/re-shards/sweep-ped-entity-player-1.0.2.1.md:325,1062.
bool landed(Person who) {
    return meeting::landed(where(who),invoke<bool>(n::PED::IS_PED_FALLING,ped(who)),
                           invoke<bool>(n::ENTITY::IS_ENTITY_IN_AIR,ped(who)));
}
meeting::TransferPoint transferPoint(Person who) {
    const auto at=where(who);
    const int interior=invoke<int>(n::INTERIOR::GET_INTERIOR_FROM_ENTITY,ped(who));
    return {at,interior,interior?0:invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,vector(at.at))};
}
bool temporary(Person who) {
    return who.model==meeting::model && same(who) && !nat::isPedAPlayer(ped(who)) &&
           nat::playerPedId()!=ped(who) && invoke<Ped>(n::PLAYER::_GET_PARTNER_PED)!=ped(who) &&
           !invoke<Entity>(n::PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX,ped(who)).valid();
}
bool ours(Person who) {
    return temporary(who) &&
           invoke<bool>(n::ENTITY::DOES_ENTITY_BELONG_TO_THIS_SCRIPT,ped(who));
}
// Only the exact result of our just-completed request can enter this path.
// An existing mission entity belonging to another script is never claimed.
bool acquire(Person who) {
    if (!temporary(who) || invoke<bool>(n::PED::IS_PED_USING_ANY_SCENARIO,ped(who),false))
        return false;
    if (!invoke<bool>(n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,ped(who)))
        invoke<void>(n::ENTITY::SET_ENTITY_AS_MISSION_ENTITY,ped(who),true,false);
    return ours(who);
}

// VISE 1.1.0 tracked_spawn.cpp:860-875 supplies the model's outfit via
// _CREATE_PED_OUTFIT_VARIANT. Its asynchronous result can start hidden.
// See docs/re-deep/entity-lifecycle-1.0.2.1.md:107-114 and
// scripts/lib/npc_director.luau:501-510. Both visibility writes are required.
void introduce(Person who) {
    const auto actor=ped(who);
    invoke<void>(n::ENTITY::SET_ENTITY_VISIBLE,actor,true);
    invoke<void>(n::ENTITY::SET_ENTITY_ALPHA,actor,255,false);
    invoke<void>(n::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,actor,true);
    invoke<void>(n::TASK::TASK_STAND_STILL,actor,-1);
}
meeting::Appearance appearance(Person who) {
    const auto actor=ped(who);
    return {nat::isPedReadyToRender(actor),invoke<bool>(n::ENTITY::IS_ENTITY_VISIBLE,actor),
            invoke<int>(n::ENTITY::GET_ENTITY_ALPHA,actor)};
}
bool safeBody(Person who) {
    if (!alive(who)) return false;
    const auto p=ped(who);
    return !invoke<bool>(n::PED::IS_PED_IN_ANY_VEHICLE,p,false,false,false) &&
           !invoke<bool>(n::PED::IS_PED_IN_COMBAT,p,Ped{}) &&
           !invoke<bool>(n::PED::IS_PED_IN_MELEE_COMBAT,p) &&
           !invoke<bool>(n::PED::IS_PED_FLEEING,p) &&
           !invoke<bool>(n::PED::IS_PED_RAGDOLL,p) && !invoke<bool>(n::TASK::IS_PED_CUFFED,p);
}
bool safeTransfer(const ClubWorld& club,Person who,int interior) {
    // Match ClubWorld::safeActor's physical vetoes when its normal interior
    // predicate is unavailable. The caller checks the fallback for missing IDs.
    return (interior ? club.safeActor(who) : safeBody(who)) && appearance(who).present();
}
bool dressed(Person who,meeting::Appearance look) {
    // A preset is optional on a streamed model. The bundled ViceHook can
    // also read the actually worn pieces without copying any item to WI.
    // VISE 1.1.0 compat/vicehook/src/vh_0340_parity.inc:2533-2545.
    const auto outfit=invoke<u32>(n::PED::_GET_EQUIPPED_OUTFIT_FOR_PED,ped(who));
    if (outfit) return look.canIntroduce(outfit,0);
    const auto worn=proc<decltype(&pedWorn)>(GetModuleHandleW(L"ViceHook.dll"),"pedWorn");
    return look.canIntroduce(0,worn?worn(ped(who),nullptr,0):-1);
}

// Same VM array format as WorldQuery. For an exclusive reservation an
// unreadable or saturated list must be distinguished from a valid empty one.
bool snapshot(const u64* array,std::array<Ped,512>& actors,size_t& count) noexcept {
    if (!array) return false;
    __try {
        count=static_cast<size_t>(array[2]);
        return count<actors.size() && nat::copyNearby(array,actors)==count;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool vacant(Person player,Person actor={},u32 booth=0,std::span<const AeActor> allowed={}) {
    if (allowed.size()>AE_MAX_OCCUPANTS) return false;
    alignas(16) u64 view[8]{};
    invoke<void>(n::PED::GET_PED_NEARBY_PEDS,ped(player),view,-1);
    std::array<Ped,512> actors{};
    size_t count{};
    if (!snapshot(reinterpret_cast<const u64*>(view[0]),actors,count)) return false;
    for (size_t i=0;i<count;++i) {
        if (actors[i]==ped(player)) continue;
        const Person other=identity(actors[i]);
        if (!other) return false;
        const bool mayYield=booth && actor && std::any_of(allowed.begin(),allowed.end(),
            [=](AeActor entry) { return meeting::listed(other,{entry.a,entry.b,entry.model},player,actor); });
        if (meeting::blocks(other,where(other),actor,booth,mayYield)) return false;
    }
    return true;
}
}

void Meeting::unload() {
    if (streaming_) invoke<void>(n::STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED,meeting::model);
    streaming_=false;
}
void Meeting::release(u64 generation,bool shutdown) {
    blocked_=false;
    if (shutdown) leaving_.reset();
    if (request_) {
        retiring_=true;
        drain(generation);
    } else {
        unload();
        bound_={};
    }
}
void Meeting::depart(u64 generation) {
    if (retiring_ || !request_) return;
    const auto who=invoke<Result>(getResult,request_).actor();
    if (!bound_.canRemove(generation,who,ours(who)) || !same(bound_.player) ||
        nat::playerPedId()!=ped(bound_.player) || !alive(who) || !appearance(who).present() ||
        !landed(who) || !invoke<bool>(n::PED::IS_PED_ON_FOOT,ped(who)) ||
        invoke<bool>(n::PED::IS_PED_USING_ANY_SCENARIO,ped(who),false) || !ours(who)) {
        release(generation);
        return;
    }
    // VISE 1.1.0 docs/re-shards/streaming-physics-ai-1.0.2.1.md:724.
    // Ten cells, including the empty vehicle handle and unused cell.
    // The speed 1.0 selects walking (ViceHook lua/lib/nav.lua:93).
    retiring_=true;
    leaving_=invoke<u32>(n::MISC::GET_GAME_TIMER);
    invoke<void>(n::TASK::TASK_GO_TO_COORD_ANY_MEANS,ped(who),
                 vector(club::hearts::rooms[1].anchor.at),1.f,Entity{},u64{},0u,-1.f);
}
void Meeting::drain(u64 generation) {
    if (!retiring_) return;
    // VISE::_CREATE_RELEASE does not cancel a pending spawn. Refuse a second
    // reservation until we receive that result, or lose the old save.
    if (generation && generation==bound_.generation) {
        const auto result=invoke<Result>(getResult,request_);
        if (result.state==1) return;
        const Person actual=result.actor();
        if (!bound_.actor && actual && acquire(actual)) bound_.actor=actual;
        if (bound_.canRemove(generation,actual,ours(actual))) {
            if (leaving_ && alive(actual) && !meeting::retire(where(actual),*leaving_,
                    invoke<u32>(n::MISC::GET_GAME_TIMER))) return;
            if (ours(actual)) {
                alignas(16) auto ref=ped(actual);
                invoke<void>(n::PED::DELETE_PED,&ref);
            }
        }
    }
    dropRequest();
}
void Meeting::dropRequest() {
    invoke<void>(releaseId,request_);
    request_=0;
    retiring_=false;
    revealed_=false;
    introduced_=false;
    leaving_.reset();
    bound_={};
    unload();
}
MeetingState Meeting::block(u64 generation) {
    release(generation);
    blocked_=true;
    return MeetingState::Blocked;
}

bool Meeting::canRestore(const World& w) const {
    return request_ && !retiring_ && bound_.canRestore(w,identity(nat::playerPedId()));
}

bool Meeting::playerInSound(const World& w) const {
    return w.readable && w.generation && w.lucia && w.inside && w.venue==Venue::Hearts &&
           w.player && w.player==identity(nat::playerPedId()) &&
           nativeExists(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY) && meeting::inSound(where(w.player));
}

bool Meeting::canLeaveBooth(const ClubWorld& club,const World& w,const Settings& cfg) const {
    if (!w.player || identity(nat::playerPedId())!=w.player ||
        !nativeExists(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY) ||
        !nativeExists(n::PED::IS_PED_ON_FOOT) || !nativeExists(n::PED::IS_PED_USING_ANY_SCENARIO) ||
        !nativeExists(n::PED::GET_PED_NEARBY_PEDS)) return false;
    const bool busy=request_ || streaming_ || bound_.player || bound_.actor || retiring_ || leaving_;
    const auto index=meeting::recoveryBooth(w,cfg,where(w.player),busy);
    return index && club.safeActor(w.player) && invoke<bool>(n::PED::IS_PED_ON_FOOT,ped(w.player)) &&
           !invoke<bool>(n::PED::IS_PED_USING_ANY_SCENARIO,ped(w.player),false) &&
           vacant(w.player,{},index) && identity(nat::playerPedId())==w.player &&
           meeting::booth(where(w.player))==index;
}

bool Meeting::presentPair(const ClubWorld& club,const World& w,const Settings& cfg) const {
    if (!request_ || retiring_ || blocked_ || !introduced_ || !bound_.actor || !meeting::eligible(w,cfg) ||
        bound_.generation!=w.generation || w.player!=bound_.player ||
        identity(nat::playerPedId())!=w.player || !club.safeActor(w.player)) return false;
    const auto actor=invoke<Result>(getResult,request_).actor();
    if (!bound_.matches(w,actor,ours(actor)) || !club.safeActor(actor) ||
        !appearance(actor).present() || !nat::isPedMale(ped(actor))) return false;
    return true;
}

bool Meeting::awaitingArrival(const ClubWorld& club,const World& w,const Settings& cfg,
                              u32 seat,std::span<const AeActor> allowed) const {
    return presentPair(club,w,cfg) && vacant(w.player,bound_.actor,seat,allowed) &&
           same(w.player) && ours(bound_.actor);
}

bool Meeting::valid(const ClubWorld& club,const World& w,const Settings& cfg,
                    Activity kind,bool atDestination,std::optional<u32> placeId,
                    std::span<const AeActor> allowed) const {
    if (!presentPair(club,w,cfg)) return false;
    const auto actor=bound_.actor;
    const auto player=where(w.player),other=where(actor);
    if (!player.room || !other.room || !meeting::pair(player,other,kind,atDestination)) return false;
    if (placeId) {
        const auto index=meeting::destination(player,kind);
        const auto scene=kind==Activity::Private ? AE_SEATED : AE_EXTRA;
        // Match provider::Offer's stable layout ID, not a filtered index.
        if (!index || *placeId!=((u32(site().id)<<16)|(u32(scene)<<8)|index)) return false;
    }
    if (kind==Activity::None) {
        if (!landed(actor) || !appearance(w.player).present()) return false;
        for (auto person:{w.player,actor}) {
            if (!invoke<bool>(n::PED::IS_PED_ON_FOOT,ped(person)) ||
                invoke<bool>(n::PED::IS_PED_USING_ANY_SCENARIO,ped(person),false)) return false;
        }
    }
    const auto seat=kind==Activity::Private?meeting::booth({player.at,meeting::boothRoom}):
                                            meeting::booth(player);
    if (kind!=Activity::Private) allowed={};
    return vacant(w.player,actor,seat,allowed) && same(w.player) && ours(actor);
}

meeting::ReturnFrame Meeting::retained(const World& w,const Settings& cfg) const {
    using meeting::Leg;
    const auto reject=[](std::string_view reason) {
        return meeting::ReturnFrame{Leg::Invalid,Leg::Invalid,false,reason};
    };
    if (!request_ || retiring_ || blocked_ || !introduced_ || !bound_.actor ||
        !bound_.player || !w.readable || w.generation!=bound_.generation) return reject("binding");
    const bool leadGap=!w.player.model && w.player.a==bound_.player.a && w.player.b==bound_.player.b;
    if (!leadGap) {
        if (!bound_.canRestore(w,identity(nat::playerPedId()))) return reject("lead_identity");
        if (!w.eligible(cfg) || !w.accepting || !w.story.allows(Venue::Hearts) ||
            w.venue!=(w.inside?Venue::Hearts:Venue::None)) return reject("venue");
        if (!safeBody(w.player)) return reject("lead_body");
    }
    if (!leadGap && cfg.blockWithJason) {
        if (w.jasonInside) return reject("partner");
        if (!w.inside) {
            const auto companion=invoke<Ped>(n::PLAYER::_GET_PARTNER_PED);
            if (companion.valid()) {
                const auto partner=identity(companion);
                if (!partner || site().bounds.contains(position(partner))) return reject("partner");
            }
        }
    }
    const auto jack=invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,vector(site().interiorSample));
    const auto wrongInterior=[jack](Person who) {
        const int id=invoke<int>(n::INTERIOR::GET_INTERIOR_FROM_ENTITY,ped(who));
        return jack>0 && id && id!=jack;
    };
    if (!leadGap && wrongInterior(w.player)) return reject("lead_interior");
    const auto player=leadGap?Leg::Missing:Leg::Updating;
    const auto ref=invoke<Result>(getResult,request_);
    const auto actor=bound_.actor;
    // A missing native read can only delay this very request. Never adopt
    // another guest, even if the model matches or only one cell changed.
    if (ref.state==2 && (ref.a!=actor.a || ref.b!=actor.b)) return reject("spawn");
    const auto observed=identity(ped(actor));
    // A streamed ped can still have its handle while GET_ENTITY_MODEL is
    // zero. Only wait on that request. Any positive mismatch is final.
    if (!observed) return {player,Leg::Missing};
    if (observed!=actor || !nat::isPedMale(ped(actor))) return reject("guest_identity");
    if (!bound_.canRemove(w.generation,observed,ours(actor))) return reject("guest_owner");
    if (!safeBody(actor)) return reject("guest_body");
    if (wrongInterior(actor)) return reject("guest_interior");
    return {player,ref.state==2?Leg::Updating:Leg::Missing};
}

meeting::ReturnFrame Meeting::returning(const World& w,const Settings& cfg,u32 seat,
                                        std::span<const AeActor> allowed) const {
    using meeting::Leg;
    const auto pair=retained(w,cfg);
    if (!pair.valid() || pair.player==Leg::Missing || pair.guest==Leg::Missing) return pair;
    const auto actor=bound_.actor;
    const auto jack=invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,vector(site().interiorSample));
    const auto player=meeting::returnLeg(transferPoint(w.player),jack,seat);
    const auto guest=meeting::returnLeg(transferPoint(actor),jack,seat);
    if (player==Leg::Invalid || guest==Leg::Invalid)
        return {player,guest,false,player==Leg::Invalid?"lead_route":"guest_route"};
    const auto occupied=player==Leg::Booth || guest==Leg::Booth ? seat : 0;
    // A cluttered or incomplete census is a veto for this frame. Never
    // mistake a delay while AE restores the other visitors for a lost guest.
    const bool blocked=!vacant(w.player,actor,occupied,allowed);
    if (!ours(actor) || identity(nat::playerPedId())!=w.player)
        return {Leg::Invalid,Leg::Invalid,false,"recheck"};
    return {player,guest,blocked};
}

bool Meeting::bringBack(const ClubWorld& club,const World& w,const Settings& cfg,
                        meeting::ReturnTrip& trip,std::span<const AeActor> allowed) const {
    // Only the same released WI-created temporary, still in the exact
    // reserved booth. No new spawn, task clear, unfreeze or player movement.
    const auto actor=bound_.actor;
    if (!meeting::eligible(w,cfg) || !actor || !trip.unverified || trip.moved ||
        !nativeExists(n::ENTITY::_IS_ENTITY_FROZEN) || !nativeExists(n::ENTITY::IS_ENTITY_ATTACHED) ||
        !nativeExists(n::ENTITY::SET_ENTITY_COORDS_NO_OFFSET) ||
        !within(trip.origin,meeting::sound.anchor.at,.55f,.25f) ||
        !trip.mayMove(returning(w,cfg,trip.seat(),allowed))) return false;
    for (const auto who:{w.player,actor}) {
        const auto p=ped(who);
        if (!club.safeActor(who) || !appearance(who).present() ||
            invoke<bool>(n::ENTITY::_IS_ENTITY_FROZEN,p) ||
            invoke<bool>(n::ENTITY::IS_ENTITY_ATTACHED,p) ||
            invoke<bool>(n::PED::IS_PED_FALLING,p) || invoke<bool>(n::ENTITY::IS_ENTITY_IN_AIR,p) ||
            !invoke<bool>(n::PED::IS_PED_ON_FOOT,p) ||
            invoke<bool>(n::PED::IS_PED_USING_ANY_SCENARIO,p,false)) return false;
    }
    if (!dressed(actor,appearance(actor)) || !landed(w.player) || !soundFloor(w.player,trip.origin) ||
        !invoke<bool>(n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,ped(actor)) ||
        !trip.mayMove(returning(w,cfg,trip.seat(),allowed))) return false;
    const auto here=position(w.player);
    if (!within(here,trip.origin,2.4f) || within(here,trip.origin,.85f)) return false;
    trip.moved=true; // the native has no success result. Only the next tick can confirm it.
    invoke<void>(n::ENTITY::SET_ENTITY_COORDS_NO_OFFSET,ped(actor),vector(trip.origin),FALSE,FALSE,FALSE,-1.f);
    return true;
}

bool Meeting::reunited(const ClubWorld& club,const World& w,const Settings& cfg) const {
    // Keep the same reservation through streaming, unfreeze and stand-up.
    // A confirmed RELEASE is not by itself permission to start dialogue.
    if (!valid(club,w,cfg) || !nativeExists(n::ENTITY::_IS_ENTITY_FROZEN) ||
        !nativeExists(n::ENTITY::IS_ENTITY_ATTACHED)) return false;
    for (const auto who:{w.player,bound_.actor}) {
        if (invoke<bool>(n::ENTITY::_IS_ENTITY_FROZEN,ped(who)) ||
            invoke<bool>(n::ENTITY::IS_ENTITY_ATTACHED,ped(who))) return false;
    }
    return landed(w.player) && dressed(bound_.actor,appearance(bound_.actor));
}

bool Meeting::transferring(const ClubWorld& club,const World& w,const Settings& cfg,
                           std::span<const AeActor> allowed) const {
    if (!request_ || retiring_ || blocked_ || !introduced_ || !bound_.actor ||
        !w.eligible(cfg) || !w.accepting || !w.story.allows(Venue::Hearts) ||
        w.venue!=(w.inside?Venue::Hearts:Venue::None) ||
        identity(nat::playerPedId())!=w.player) return false;
    const auto actor=invoke<Result>(getResult,request_).actor();
    if (!bound_.matches(w,actor,ours(actor)) || !nat::isPedMale(ped(actor))) return false;
    const int jack=invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,vector(site().interiorSample));
    const auto player=transferPoint(w.player),other=transferPoint(actor);
    if (!meeting::awaitingInterior(player,other,jack) || (!w.inside && player.interior) ||
        !safeTransfer(club,w.player,player.interior) || !safeTransfer(club,actor,other.interior))
        return false;
    if (cfg.blockWithJason) {
        if (w.jasonInside) return false;
        // ClubWorld does not sample the partner when Lucia's interior is 0.
        const auto companion=invoke<Ped>(n::PLAYER::_GET_PARTNER_PED);
        if (companion.valid()) {
            const auto partner=identity(companion);
            if (!partner || club.inside(partner) || site().bounds.contains(position(partner))) return false;
        }
    }
    const auto seat=meeting::booth({player.where.at,meeting::boothRoom});
    return vacant(w.player,actor,seat,allowed) && identity(nat::playerPedId())==w.player && ours(actor);
}

MeetingState Meeting::tick(const ClubWorld& club,const World& w,const Settings& cfg,bool eligible,
                           u32 technicalNow) {
    const auto generation=w.readable?w.generation:0;
    if (!eligible || !meeting::eligible(w,cfg) || !club.safeActor(w.player) ||
        identity(nat::playerPedId())!=w.player) {
        release(generation);
        return MeetingState::Idle;
    }
    if (retiring_) return leaving_?MeetingState::Waiting:MeetingState::Blocked;
    if (!nativeExists(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY)) return block(generation);
    const auto player=where(w.player);
    if (blocked_) return MeetingState::Blocked;
    if (!bound_.player) {
        if (!supported()) return block(generation);
        bound_={generation,w.player,{}};
        started_=technicalNow;
    } else if (bound_.generation!=generation || bound_.player!=w.player)
        return block(generation);
    // One deadline covers the model, safe floor, spawn and visible outfit.
    // Once the guest is ready, walking over to him is up to the player.
    if (!introduced_ && meeting::expired(started_,technicalNow))
        return block(generation);
    if (!bound_.actor) {
        if (!request_ && (!meeting::canSpawn(player) ||
            !invoke<bool>(n::PED::IS_PED_ON_FOOT,ped(w.player))))
            return MeetingState::Waiting;
        if (!streaming_) {
            invoke<void>(n::STREAMING::REQUEST_MODEL,meeting::model,false);
            // VISE 1.1.0 docs/re-shards/streaming-physics-ai-1.0.2.1.md:266.
            invoke<void>(n::STREAMING::REQUEST_COLLISION_AT_COORD,vector(meeting::sound.anchor.at));
            streaming_=true;
        }
        if (!request_) {
            if (!invoke<bool>(n::STREAMING::HAS_MODEL_LOADED,meeting::model))
                return MeetingState::Loading;
            // The room can stream after the player registers downstairs.
            // Never use the standing anchor as a fallback for a missing floor.
            const auto origin=soundFloor(w.player);
            if (!origin) return MeetingState::Loading;
            if (!vacant(w.player)) return MeetingState::Waiting;
            request_=invoke<u32>(createPed,meeting::model,vector(origin->at),origin->yaw);
            if (!request_) return block(generation);
            return MeetingState::Loading;
        }
        const auto result=invoke<Result>(getResult,request_);
        if (result.state==1) return MeetingState::Loading;
        const Person actor=result.actor();
        if (!actor || !acquire(actor)) {
            // A rejected identity is final. Never try to claim it again
            // during the pending-spawn cleanup path.
            dropRequest();
            return block(generation);
        }
        bound_.actor=actor;
        return MeetingState::Loading;
    }
    const auto actor=bound_.actor;
    if (!bound_.matches(w,invoke<Result>(getResult,request_).actor(),ours(actor)))
        return block(generation);
    if (!revealed_) {
        if (!alive(actor) || !nat::isPedMale(ped(actor))) return block(generation);
        if (!landed(actor) || !club.inside(actor) ||
            !invoke<bool>(n::PED::IS_PED_ON_FOOT,ped(actor))) return MeetingState::Loading;
        if (!club.safeActor(actor) || !vacant(w.player,actor) || !ours(actor))
            return block(generation);
        introduce(actor);
        revealed_=true;
        // Read back on a later tick. No dialogue or prompt on the write.
        return MeetingState::Loading;
    }
    const auto look=appearance(actor);
    if (!look.present() || (!introduced_ && !dressed(actor,look))) {
        if (introduced_) return block(generation);
        return MeetingState::Loading;
    }
    if (!club.safeActor(actor) || !landed(actor)) return block(generation);
    // A later wardrobe change by AE must not require a preset or re-dress
    // the actor during the Extra. Identity and visibility remain mandatory.
    introduced_=true;
    unload();
    if (!meeting::inSound(player) || !within(player.at,position(actor),2.4f) ||
        !appearance(w.player).present()) {
        if (!vacant(w.player,actor)) return block(generation);
        return MeetingState::Waiting;
    }
    return valid(club,w,cfg)?MeetingState::Ready:block(generation);
}
}
