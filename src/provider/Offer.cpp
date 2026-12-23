#include "provider/Offer.hpp"
#include "content/Performances.hpp"

namespace wi::provider {
namespace {
AePoint point(Point p) { return {p.x,p.y,p.z}; }
AePose pose(Pose p) { return {point(p.at),p.yaw}; }

void bounds(AePlace& place,const club::Box& box) {
    place.bounded=1;
    place.low=point(box.low);
    place.high=point(box.high);
}
u32 surfaceKind(std::string_view type) {
    if (type=="wall") return AE_WALL;
    if (type=="bench") return AE_BENCH;
    if (type=="chair") return AE_CHAIR;
    if (type=="table") return AE_TABLE;
    if (type=="bed") return AE_BED;
    return 0;
}
bool onOffer(const club::Layout& site,size_t i,Point player,const Census& people) {
    if (!site.poleAccess(player) || !within(player,site.poles[i].at,4.5f,1.35f)) return false;
    if (site.poleZones.empty()) return true;
    const auto& zone=site.poleZones[i];
    if (!zone.approach.contains(player)) return false;
    // An ongoing show reserves the entire stage, including unoccupied poles.
    return !zone.show || std::none_of(people.begin(),people.end(),[&](const auto& p) {
        return p.who.model==zone.show && zone.approach.contains(p.position);
    });
}
u32 mapKind(Activity kind) {
    switch (kind) {
    case Activity::Hug: return AE_HUG;
    case Activity::Kiss: return AE_KISS;
    case Activity::Extra: return AE_EXTRA;
    case Activity::Group: return AE_FLOOR;
    case Activity::Pole: return AE_POLE;
    case Activity::Private: return AE_SEATED;
    default: return 0;
    }
}
}
bool offersPole(const club::Layout& site,Point player,const Census& people) {
    for (size_t i=0;i<site.poles.size();++i) if (onOffer(site,i,player,people)) return true;
    return false;
}
std::vector<AeActor> permitted(Activity kind,const Census& people,Person player,Person guest) {
    std::vector<AeActor> allowed;
    for (const auto& p:people) {
        if (!p.who || p.who==player || p.who==guest) continue;
        if ((kind==Activity::Private && p.canYield) || (kind==Activity::Pole && p.stageRegular))
            allowed.push_back(actor(p.who));
    }
    return allowed;
}
Offer::Offer(const club::Layout& site,Activity kind,Person player,Person guest,
             Pose origin,const Census& people,u32 threshold)
    : occupants_(permitted(kind,people,player,guest)) {
    header_.size=sizeof(header_);
    if (!player || bool(guest)!=needsCustomer(kind) || player==guest) return;
    header_.player=actor(player);
    header_.guest=actor(guest);
    header_.kind=mapKind(kind);
    header_.holdAfterMs=kind==Activity::Private ? threshold : 0;
    // IDs are stable within an activity, including the two recesses with a
    // shared room key. Never derive identity from a filtered list index.
    auto id=[&](size_t index){ return (u32(site.id)<<16) | (header_.kind<<8) | u32(index+1); };
    if (kind==Activity::Extra) {
        for (size_t i=0;i<site.rooms.size();++i) {
            const auto& room=site.rooms[i];
            AePlace dest{};
            dest.id=id(i);
            dest.roomKey=room.key;
            dest.anchor=pose(room.anchor);
            dest.floorZ=room.floorZ;
            if (room.interior) bounds(dest,*room.interior);
            for (const auto& fixture:room.fixtures) {
                const auto code=surfaceKind(fixture.type);
                if (dest.surfaceCount==AE_MAX_SURFACES || !code) { header_.kind=0; return; }
                dest.surfaces[dest.surfaceCount++]={code,pose(fixture.surface)};
            }
            places_.push_back(dest);
        }
    } else if (kind==Activity::Private) {
        for (size_t i=0;i<site.booths.size();++i) {
            const auto& booth=site.booths[i];
            AePlace dest{};
            dest.id=id(i);
            dest.anchor=pose(booth);
            dest.floorZ=site.rooms.front().floorZ;
            dest.cushionZ=booth.cushionZ;
            const auto limits=site.boothSpace;
            dest.side=limits.side;
            dest.ahead=limits.ahead;
            dest.behind=limits.behind;
            dest.playerStand=limits.playerStand;
            dest.guestStand=limits.guestStand;
            places_.push_back(dest);
        }
    } else if (kind==Activity::Pole) {
        for (size_t i=0;i<site.poles.size();++i) {
            if (!onOffer(site,i,origin.at,people)) continue;
            AePlace dest{};
            dest.id=id(i);
            dest.anchor=pose(site.poles[i]);
            dest.reach=site.reliefRange(site.poles[i].at);
            dest.floorZ=site.poles[i].at.z-.94f;
            if (!site.poleZones.empty()) bounds(dest,site.poleZones[i].approach);
            places_.push_back(dest);
        }
    } else if (kind==Activity::Group) {
        AePlace dest{};
        dest.id=id(0);
        dest.anchor=pose(origin);
        dest.floorZ=origin.at.z-.95f;
        places_.push_back(dest);
    }
    for (const auto& ref:repertoire::collection(kind)) {
        AeStep step{};
        step.dictionary=input::joaat(ref.dictionary);
        step.lead=input::joaat(ref.lead);
        step.partner=ref.partner.empty() ? 0 : input::joaat(ref.partner);
        step.right=ref.right;
        step.forward=ref.forward;
        step.dz=ref.dz;
        step.turn=ref.turn;
        step.partnerDz=ref.partnerDz;
        for (const auto& hand:ref.supports) {
            if (step.handCount==std::size(step.hands)) { header_.kind=0; return; }
            step.hands[step.handCount++]={hand.wrist,u32(hand.arm),hand.right,hand.forward,hand.dz};
        }
        steps_.push_back(step);
    }
}
bool Offer::valid() const {
    if (!header_.kind || occupants_.size()>AE_MAX_OCCUPANTS ||
        places_.size()>AE_MAX_PLACES || steps_.size()>AE_MAX_STEPS) return false;
    if (header_.kind==AE_HUG || header_.kind==AE_KISS) return true;
    return !places_.empty() && (header_.kind==AE_EXTRA || !steps_.empty());
}
AeRequest Offer::request() const & {
    if (!valid()) return {};
    auto out=header_;
    out.placeCount=u32(places_.size());
    out.places=places_.data();
    out.stepCount=u32(steps_.size());
    out.steps=steps_.data();
    out.occupantCount=u32(occupants_.size());
    out.occupants=occupants_.data();
    return out;
}
}
