#include "host/ClubWorld.hpp"
#include "core/Meeting.hpp"
#include <cstdio>

namespace wi::host {
namespace {
bool unsafe(Ped p) {
    return invoke<bool>(n::PED::IS_PED_IN_COMBAT,p,Ped{}) ||
           invoke<bool>(n::PED::IS_PED_IN_MELEE_COMBAT,p) ||
           invoke<bool>(n::PED::IS_PED_FLEEING,p) ||
           invoke<bool>(n::PED::IS_PED_RAGDOLL,p) || invoke<bool>(n::TASK::IS_PED_CUFFED,p);
}
bool standing(Ped p) {
    return !invoke<bool>(n::PED::IS_PED_IN_ANY_VEHICLE,p,false,false,false);
}
bool owned(Person guest) {
    return same(guest) && invoke<bool>(n::ENTITY::DOES_ENTITY_BELONG_TO_THIS_SCRIPT,ped(guest));
}
// VISE 1.1.0 MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD, same ABI
// and slope tolerance as GameVenue::clearFloor in AE.
std::optional<float> ground(Point p) {
    alignas(16) float z[4]{};
    alignas(16) Vector3 normal{};
    if (!invoke<bool>(n::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,vector(p),z,&normal) ||
        !std::isfinite(z[0]) || !(normal.z>=.96f && normal.z<=1.01f)) return {};
    return z[0];
}
}
bool ClubWorld::safeActor(Person person) const {
    return alive(person) && inside(person) && standing(ped(person)) && !unsafe(ped(person));
}
bool ClubWorld::safeWhilePaused(Person person) const {
    // The pause frontend can interrupt interior sampling. It cannot grant
    // a different participant, or excuse an unsafe or released customer.
    return alive(person) && standing(ped(person)) && !unsafe(ped(person)) &&
           (person!=held_ || owned(person));
}
bool ClubWorld::inside(Person who) const {
    if (!layout_ || !interior_ || !same(who)) return false;
    const Point at=position(who);
    const auto interior=invoke<int>(n::INTERIOR::GET_INTERIOR_FROM_ENTITY,ped(who));
    const int coordinate=!interior && site().onDeck(at)
        ? invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,vector(at)) : 0;
    return site().contains(at,interior,interior_,coordinate);
}

Access ClubWorld::access(const club::Layout& site) {
    return site.access([](u64 id)->std::optional<bool> {
        if (!invoke<bool>(n::OBJECT::_HAS_DOOR_BEEN_REGISTERED,id)) return {};
        return invoke<bool>(n::OBJECT::_IS_LOCKED_DOOR,id);
    });
}
World ClubWorld::sample(const Services& services,const Readback& save,bool needPartner) {
    World w{};
    w.generation=save.generation;
    w.readable=save.known;
    layout_=nullptr;
    interior_=0;
    partner_={};
    if (!w.readable || invoke<bool>(n::STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS)) return w;
    w.loading=invoke<bool>(n::DLC::GET_IS_LOADING_SCREEN_ACTIVE);
    if (w.loading) return w;
    w.player=identity(nat::playerPedId());
    if (!alive(w.player)) return w;
    w.lucia=invoke<u32>(n::PLAYER::_GET_PLAYER_CHARACTER_HASH,0)==club::lucia;
    if (!w.lucia) return w;
    w.freeRoam=invoke<bool>(n::PLAYER::IS_PLAYER_PLAYING,0) && !services.mission();
    w.danger=unsafe(ped(w.player));
    if (!w.freeRoam || w.danger) return w;
    w.story=club::progress([](u32 hash){ return invoke<bool>(n::MISC::_CONDITION_IS_ACTIVE,hash); });
    layout_=club::locate(position(w.player));
    if (!layout_) return w;
    interior_=invoke<int>(n::INTERIOR::GET_INTERIOR_AT_COORDS,vector(site().interiorSample));
    w.inside=inside(w.player) && standing(ped(w.player));
    if (w.inside) {
        w.venue=site().id;
        partner_=invoke<Ped>(n::PLAYER::_GET_PARTNER_PED);
        w.jasonInside=needPartner && inside(identity(partner_));
    }
    return w;
}

std::string_view ClubWorld::customerIssue(const World& w,Person guest,bool menOnly,float range) const {
    return checkCustomer(w,guest,menOnly,range);
}
std::string_view ClubWorld::checkCustomer(const World& w,Person guest,bool menOnly,
                                         std::optional<float> range) const {
    if (!w.inside || !layout_) return "venue";
    if (!guest || guest.model==meeting::model || guest==w.player || ped(guest)==partner_) return "excluded";
    if (club::role(guest.model)!=club::Role::Guest && !site().localGuest(guest.model)) return "role";
    if (!inside(guest)) return same(guest) ? "interior" : "identity";
    const Ped p=ped(guest);
    if (range && !within(position(w.player),position(guest),*range)) return "range";
    if (nat::isPedAPlayer(p) || (menOnly && !nat::isPedMale(p))) return "profile";
    if (guest==held_ ? !owned(guest) : invoke<bool>(n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,p))
        return "ownership";
    if (!standing(p) || unsafe(p)) return "unsafe";
    if (!nat::adultCustomer(p,guest.model)) return "eligibility";
    return {};
}

std::vector<Person> ClubWorld::customers(const World& w,bool menOnly) const {
    std::vector<Person> result;
    if (!w.openForWork() || !inside(w.player)) return result;
    for (auto person:nearby(w.player))
        if (checkCustomer(w,person,menOnly,std::nullopt).empty() &&
            std::find(result.begin(),result.end(),person)==result.end())
            result.push_back(person);
    return result;
}

std::optional<club::DanceSpot> ClubWorld::pairSpot(const World& w,Person guest,bool menOnly,
        std::span<const club::DanceFloor> floors,bool acquired) const {
    // Before consent the guest must be free. Afterwards even our own mark
    // is insufficient unless both cells, model and script ownership match.
    if (!w.openForWork() || (acquired ? held_!=guest : bool(held_)) ||
        !customer(w,guest,menOnly,2.f) || !inside(w.player) || !alive(guest)) return {};
    for (auto id:{n::PED::IS_PED_ON_FOOT,n::PED::IS_PED_USING_ANY_SCENARIO,
                  n::PED::IS_PED_IN_GROUP,n::ENTITY::IS_ENTITY_VISIBLE,
                  n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY})
        if (!nativeExists(id)) return {};
    for (auto who:{ped(w.player),ped(guest)})
        if (!invoke<bool>(n::PED::IS_PED_ON_FOOT,who) ||
            invoke<bool>(n::PED::IS_PED_USING_ANY_SCENARIO,who,false) ||
            !invoke<bool>(n::ENTITY::IS_ENTITY_VISIBLE,who)) return {};
    if (invoke<bool>(n::PED::IS_PED_IN_GROUP,ped(guest))) return {};
    const auto room=invoke<u32>(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,ped(w.player));
    const auto other=invoke<u32>(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,ped(guest));
    const auto a=position(w.player),b=position(guest);
    auto spot=club::matchFloor(site(),floors,room,other,a,b);
    if (floors.empty()) {
        if (!room || room==0xffffffffu || room!=other ||
            !nativeExists(n::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD)) return {};
        const auto first=ground(a),last=ground(b);
        const auto middle=ground({(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f});
        if (!first || !middle || !last) return {};
        const auto& f=measured_.floor;
        if (measured_.player==w.player && measured_.guest==guest &&
            measured_.generation==w.generation && std::abs(*middle-f.floorZ)<=.12f &&
            std::abs(*first-f.floorZ)<=.12f && std::abs(*last-f.floorZ)<=.12f)
            spot=club::matchFloor(site(),{&f,1},room,other,a,b);
        if (!spot) {
            // Never move an accepted strip under the actors. A changed
            // offer gets a fresh ID so the previous prompt cannot commit it.
            if (acquired) return {};
            const u32 next=nextFloor_%255u+1u;
            spot=club::measuredFloor(site(),room,other,a,b,*first,*middle,*last,next);
            if (!spot) return {};
            measured_={w.generation,w.player,guest,spot->floor};
            nextFloor_=next;
        }
    }
    if (!spot || !same(w.player) || !same(guest) || (acquired && !owned(guest))) return {};
    return spot;
}

bool ClubWorld::keep(Person guest) {
    if (held_) return held_==guest && owned(guest);
    if (!alive(guest) || invoke<bool>(n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,ped(guest))) return false;
    // Keep just the consenting ambient guest through streaming and scene
    // changes. The last flag forbids taking over another script's actor.
    invoke<void>(n::ENTITY::SET_ENTITY_AS_MISSION_ENTITY,ped(guest),true,false);
    if (!owned(guest)) return false;
    held_=guest;
    return true;
}
void ClubWorld::release() {
    if (held_ && owned(held_)) {
        // The native clears the full two-cell reference passed by address.
        alignas(16) Ped ref=ped(held_);
        invoke<void>(n::ENTITY::SET_PED_AS_NO_LONGER_NEEDED,&ref);
    }
    forget();
}

bool ClubWorld::atReception(const World& w,Person staff) const {
    if (w.venue==Venue::Hearts) return receptionPost(w,staff)!=ReceptionPost::None;
    return w.openForWork() && layout_ && w.venue==site().id && site().reception(position(w.player));
}
ReceptionPost ClubWorld::receptionPost(const World& w,Person staff) const {
    if (!w.openForWork() || w.venue!=Venue::Hearts || !layout_ || site().id!=w.venue)
        return ReceptionPost::None;
    const auto me=position(w.player);
    const auto fixed=club::hearts::postAt(me);
    if (fixed!=ReceptionPost::None || !staff || !club::hearts::frontHall(me)) return fixed;
    // Preserve the original staff reference through the dialogue. A
    // different clerk cannot validate the extended approach mid-line.
    return club::hearts::postAt(me,receptionist(w,staff));
}
bool ClubWorld::receptionist(const World& w,Person staff) const {
    if (!w.inside) return false;
    const auto me=position(w.player);
    if (site().reception(me))
        return inside(staff) && site().attendant(staff.model,position(staff)) &&
               within(me,position(staff),3.5f) && alive(staff) && !unsafe(ped(staff));
    if (site().id!=Venue::Hearts || !club::hearts::frontHall(me) ||
        !staff || staff==w.player || staff.model==meeting::model || ped(staff)==partner_ ||
        !inside(staff)) return false;
    const auto p=ped(staff);
    const auto at=position(staff);
    if (!within(me,at,2.85f,.65f) || !nativeExists(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY)) return false;
    // VISE 1.1.0 sweep-ped-entity-player-1.0.2.1.md:363 (ped, hash32).
    const bool booth=staff.model!=club::hearts::attendants[0] &&
        nativeExists(n::PED::IS_PED_USING_SCENARIO_HASH) &&
        invoke<bool>(n::PED::IS_PED_USING_SCENARIO_HASH,p,club::hearts::hostessStand);
    if (!booth && staff.model!=club::hearts::attendants[0]) return false;
    const auto room=invoke<u32>(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,ped(w.player));
    const auto other=invoke<u32>(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,p);
    return club::hearts::frontDesk(me,room,at,other,staff.model,booth) &&
           !nat::isPedAPlayer(p) && alive(staff) && !unsafe(p) && standing(p) &&
           nat::isPedReadyToRender(p) && invoke<bool>(n::ENTITY::IS_ENTITY_VISIBLE,p) &&
           nativeExists(n::ENTITY::GET_ENTITY_SPEED) &&
           invoke<float>(n::ENTITY::GET_ENTITY_SPEED,p)<=.15f && same(staff);
}

bool ClubWorld::performer(const World& w,Person dancer) const {
    return w.inside && site().dancer(dancer.model) && inside(dancer) &&
           within(position(w.player),position(dancer),3.6f) && alive(dancer) && !unsafe(ped(dancer)) &&
           !nat::isPedMale(ped(dancer)) && !invoke<bool>(n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,ped(dancer));
}

std::vector<Person> ClubWorld::nearby(Person me) const {
    std::vector<Ped> handles;
    // Copy the native-owned array before any nested native can reuse it.
    nat::forEachNearbyPed(ped(me),[&](Ped p){if (p!=ped(me)) handles.push_back(p);});
    std::vector<Person> actors;
    for (Ped p:handles) {
        Person who=identity(p);
        if (who) actors.push_back(who);
    }
    return actors;
}
provider::Census ClubWorld::candidates(const World& w,CrowdCounts* counts) const {
    provider::Census result;
    if (counts) *counts={};
    if (!w.inside || !layout_) return result;
    for (auto p:nearby(w.player)) {
        if (p==held_ || ped(p)==partner_) continue;
        if (counts) ++counts->nearby;
        if (!inside(p)) { if (counts) ++counts->otherInterior; continue; }
        if (nat::isPedAPlayer(ped(p)) || !alive(p)) { if (counts) ++counts->unsafe; continue; }
        const auto at=position(p);
        const auto entity=ped(p);
        const bool mission=invoke<bool>(n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,entity);
        const bool dancer=site().dancer(p.model) && p.model!=club::delights::headliner;
        const bool stage=dancer && site().atPole(at) && mission && !nat::isPedMale(entity);
        const bool canYield=p.model!=meeting::model && p.model!=club::delights::headliner &&
                            (dancer || !mission);
        const bool safe=!unsafe(entity);
        if (counts) {
            if (!canYield) ++counts->protectedRole;
            else if (!safe) ++counts->unsafe;
        }
        result.push_back({p,at,canYield && safe,stage && safe});
    }
    return result;
}
Cast ClubWorld::find(const World& w,const Settings& cfg,Person declined) {
    Cast cast{};
    if (!w.inside) return cast;
    const Point me=position(w.player);
    
    auto consider=[&](Person& best,Person p,Point pos) {
        if (!best || distance2(me,pos)<distance2(me,position(best))) best=p;
    };
    for (Person p:nearby(w.player)) {
        const Point pos=position(p);
        if (!within(me,pos,3.6f)) continue;
        if (receptionist(w,p)) consider(cast.desk,p,pos);
        else if (performer(w,p)) consider(cast.dancer,p,pos);
        else if (p!=declined && customer(w,p,cfg.menOnly,2.4f)) consider(cast.guest,p,pos);
    }
    if (site().poleAccess(me) && std::any_of(site().poles.begin(),site().poles.end(),
        [me](const auto& pole){ return within(me,pole.at,4.5f,1.35f); }))
        cast.pole=provider::offersPole(site(),me,candidates(w));
    return cast;
}
void ClubWorld::describe(const World& w) const {
    if (!w.player) return;
    const auto me=position(w.player);
    char line[256]{};
    std::snprintf(line,sizeof(line),"save=%llu player=%u free=%u danger=%u chapter=%u meet=%u deal=%u boobie=%u inside=%u venue=%u interior=%d pos=%.2f %.2f %.2f",
        w.generation,w.lucia,w.freeRoam,w.danger,w.story.chapter3Reached,w.story.welcome,
        w.story.dealer,w.story.boobie,w.inside,unsigned(w.venue),interior_,me.x,me.y,me.z);
    log(line);
    if (layout_) for (auto other:nearby(w.player)) {
        auto here=position(other);
        if (!within(me,here,6.5f)) continue;
        auto entry=club::lookup(other.model);
        const auto p=ped(other);
        std::snprintf(line,sizeof(line),"nearby model=%016llX name=%.78s role=%u male=%u mission=%u inside=%u guest=%u pos=%.2f %.2f %.2f",
            other.model,entry ? entry->name : "?",unsigned(club::role(other.model)),
            nat::isPedMale(p),invoke<bool>(n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,p),
            inside(other),customer(w,other,true,6.5f),here.x,here.y,here.z);
        log(line);
    }
}
}
