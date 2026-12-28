#pragma once
#include "core/Shift.hpp"
#include "host/ClubWorld.hpp"
#include <array>
#include <cmath>
#include <optional>

namespace wi::host {
// Pilot for the Jack only. Never claim an entity or change tasks, visibility,
// global input or other players. The game exposes one bit, not a script owner.
class Approach {
    // VISE 1.1.0 docs/re-deep/discovered-unnamed-natives.md:70 and
    // re-shards/sweep-ped-entity-player-1.0.2.1.md:1423,1597. Local story
    // player 0 and a complete two-cell entity (3 cells to read, 4 to set).
    static constexpr auto get=n::PLAYER::_GET_IS_BLOCKED_ENTITY_FOR_PLAYER_INTERACTION;
    static constexpr auto set=n::PLAYER::_SET_BLOCK_ENTITY_FOR_PLAYER_INTERACTION;
    static std::optional<bool> blocked(Person target) {
        // invoke<bool> maps an absent native result to false. That must not
        // be treated as proof that this bit was originally clear.
        nativeInit(get);
        vh::push(0);
        vh::push(ped(target));
        const auto result=nativeCall();
        if (!result) return {};
        return (result[0]&0xffu)!=0;
    }
    static u32 room(Person actor) {
        return invoke<u32>(n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,ped(actor));
    }
    static bool supported() {
        for (auto id:{get,set,n::INTERIOR::GET_ROOM_KEY_FROM_ENTITY,
            n::PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX,n::PLAYER::_GET_PARTNER_PED,
            n::ENTITY::IS_ENTITY_A_MISSION_ENTITY,n::PED::IS_PED_IN_GROUP,
            n::PED::IS_PED_ON_FOOT,n::PED::IS_PED_USING_ANY_SCENARIO,
            n::ENTITY::IS_ENTITY_VISIBLE})
            if (!nativeExists(id)) return false;
        return true;
    }
    static bool allowed(const World& w,const ClubWorld& venue,Person who,u32 hall) {
        // The two measured Jack models are listed in content/clubs/Hearts.hpp.
        // A model never overrides a live mission, story or partner binding.
        const auto p=ped(who);
        return who!=w.player && club::hearts::layout.dancer(who.model) &&
            venue.performer(w,who) && room(who)==hall && !nat::isPedAPlayer(p) &&
            invoke<Ped>(n::PLAYER::_GET_PARTNER_PED)!=p &&
            !invoke<Entity>(n::PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX,p).valid() &&
            !invoke<bool>(n::PED::IS_PED_IN_GROUP,p) &&
            invoke<bool>(n::PED::IS_PED_ON_FOOT,p) &&
            !invoke<bool>(n::PED::IS_PED_USING_ANY_SCENARIO,p,false) &&
            nat::isPedReadyToRender(p) && invoke<bool>(n::ENTITY::IS_ENTITY_VISIBLE,p) &&
            !venue.site().atPole(position(who));
    }
    struct Seen { Person who{}; Point at{}; };
    std::array<Seen,8> last_{};
    size_t count_{};
    Point from_{};
    Person owner_{},target_{};
    u64 generation_{};
    u32 hall_{},scan_{};
    bool returning_{};

    bool bound(const World& w) const {
        return w.generation==generation_ && w.readable && !w.loading && w.lucia &&
            w.player==owner_ && identity(nat::playerPedId())==owner_ &&
            invoke<u32>(n::PLAYER::_GET_PLAYER_CHARACTER_HASH,0)==club::lucia && same(target_);
    }
    bool approaching(Person who,Point now,Point here) const {
        const auto range=[](Point a,Point b) { return std::hypot(a.x-b.x,a.y-b.y); };
        for (size_t i=0;i<count_;++i) if (last_[i].who==who) {
            // Most of her own horizontal step must be towards Lucia's prior
            // position, and the actual gap must shrink too. Ignore changes
            // in floor height, sideways drift or movement by Lucia alone.
            const auto prior=range(last_[i].at,from_);
            const auto step=range(last_[i].at,now);
            return prior-range(here,now)>=.12f &&
                   prior-range(from_,now)>=std::max(.12f,.7f*step);
        }
        return false;
    }
    void finish(const char* result) {
        *this={};
        log(std::string("Approach release=")+result);
    }
public:
    void forget() {
        if (target_) finish("binding_lost");
        else *this={};
    }
    void release(const World& w) {
        if (!target_) { forget(); return; }
        returning_=true;
        if (!w.readable || w.loading) return; // No operation on an unverified save.
        if (!bound(w)) { forget(); return; }
        if (!nativeExists(get) || !nativeExists(set)) return;
        const auto held=blocked(target_);
        if (!held) return;
        if (!*held) { finish("already_clear"); return; }
        if (!bound(w)) { forget(); return; }
        invoke<void>(set,0,ped(target_),false);
        // Never write twice against a bit another script could have taken.
        finish(bound(w) && blocked(target_)==false?"confirmed":"unverified");
    }
    void tick(const World& w,const ClubWorld& venue,const Shift& job,u32 dt,bool enabled) {
        if (generation_ && generation_!=w.generation && w.readable) forget();
        if (!enabled || returning_ || !w.readable || !w.generation || !w.lucia ||
            !w.freeRoam || w.loading || w.danger || !w.openForWork() ||
            w.venue!=Venue::Hearts || !job.onDuty() || job.venue()!=Venue::Hearts ||
            job.owner()!=w.player || job.busy() || job.vip()) {
            release(w);
            return;
        }
        if (target_) {
            if (!bound(w)) { forget(); return; }
            if (room(owner_)!=hall_ || !allowed(w,venue,target_,hall_) ||
                !within(position(owner_),position(target_),2.8f,.75f)) {
                release(w);
                return;
            }
            if (nativeExists(get) && blocked(target_)==false) finish("already_clear");
            return;
        }
        // Observe only nearby dancers during a normal shift. One snapshot is
        // not evidence of approach, and a stalled clock cannot generate it.
        if (!dt) { count_=scan_=0; return; }
        if (scan_>dt) { scan_-=dt; return; }
        scan_=150;
        if (!supported()) { count_=0; return; }
        const u32 hall=room(w.player);
        if (!hall || hall==0xffffffffu) { count_=0; return; }
        if (owner_!=w.player || hall!=hall_) count_=0;
        owner_=w.player;
        generation_=w.generation;
        hall_=hall;
        const auto here=position(owner_);
        std::array<Seen,8> next{};
        size_t count{};
        Person closest{};
        float best=2.4f*2.4f;
        for (const auto who:venue.nearby(owner_)) {
            if (!allowed(w,venue,who,hall)) continue;
            const auto there=position(who);
            if (!within(here,there,3.6f,.75f)) continue;
            if (count<next.size()) next[count++]={who,there};
            const float d=distance2(here,there);
            if (d<best && approaching(who,there,here)) { best=d; closest=who; }
        }
        from_=here;
        last_=next;
        count_=count;
        if (!closest || blocked(closest)!=false) return;
        target_=closest;
        if (!bound(w)) { target_={}; return; }
        invoke<void>(set,0,ped(target_),true);
        if (!bound(w)) { forget(); return; }
        const auto readback=blocked(target_);
        if (readback==false) { target_={}; log("Approach acquire=refused"); }
        else if (!readback) { returning_=true; log("Approach acquire=unverified"); }
        else log("Approach acquire=confirmed");
    }
};
}
