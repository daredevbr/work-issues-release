#pragma once

#include "core/Save.hpp"
#include "core/Career.hpp"
#include <algorithm>
#include <array>
#include <random>
#include <span>

namespace wi::wardrobe {
constexpr u32 basePack = 0x44E21C90;

struct Look {
    u32 top, bottom, shoes;
    u32 overlay{}, necklace{}; // Zero means this set has no such piece.

    constexpr bool contains(u32 item) const {
        return item && (item==top || item==bottom || item==shoes || item==overlay || item==necklace);
    }
};

// Seven combinations observed on club performers, plus the original skirt
// set. Only garment IDs are borrowed, never body or face data.
// A fixed allowlist works even when the floor hasn't streamed at reception.
// Each top is also a stable ID for the last outfit in a story save.
constexpr u32 choker=0x932B8C0A;
inline constexpr std::array looks{
    Look{0xE97CCF51,0x2CB86184,0xB9871841,0x93347FF9,choker},
    Look{0xEA6DAEF8,0x7B417529,0x8FFCDE83,0x4FFB4EB0,choker},
    Look{0x8B88A76E,0x80E30188,0xE9B15995,0xF05984F3},
    Look{0xF0B036FD,0x28EC9D87,0x29943FC5,0,choker},
    Look{0xF7BA6BCC,0xD4EB5470,0xB9871841,0,choker},
    Look{0xC44CDB3B,0xEBB43DA9,0x0C3EBF17,0,choker},
    Look{0xC1F757B2,0x096894DA,0x56F19DF2},
    Look{0xA60BCE23,0xD4EB5470,0xFB74931B,0xAC75D41A,0x5981B546}
};
// The 0.1.5 set is also the streaming fallback and part of save recovery.
inline constexpr const Look& classic=looks.back();

// A replacement after a partial application must not share a rejected
// garment or require another layer. The Jack has several such outfits.
constexpr bool alternate(const Look& selected,const Look& other) {
    return !other.overlay && !selected.contains(other.top) &&
        !selected.contains(other.bottom) && !selected.contains(other.shoes);
}
static_assert([] {
    for (const auto& first:looks) {
        size_t count=0;
        for (const auto& other:looks) if (alternate(first,other)) ++count;
        if (count<2) return false; // Still a choice after excluding the last successful look.
    }
    return true;
}());

// Observed combinations worn by the two Nine1Nine performer models.
// Accessories are optional. Incompatible body and makeup slots stay out.
inline constexpr std::array nineLooks{
    Look{0x94818A81,0xC5AF67C2,0xEE231CC2,0,0x7B862DF9},
    Look{0xDAB3698B,0x69E5A35B,0xEE231CC2,0,0x122A99CB},
    Look{0x68C4C52A,0x40E3577F,0xD4216AAC,0,0x82E23C37},
    Look{0xB1E96DB4,0x0021373E,0xD4216AAC,0,0x1EF2E897},
    Look{0xEEA16A0E,0x5258DD27,0xB9871841,0,0x43C91C22},
    Look{0xCA68F99B,0xB4FBAB2E,0x8EB2EFD8,0,0xF3F9C0ED},
    Look{0x0CAEA199,0xD4EB5470,0x11FE2CA2,0,0xDA7AB63A},
    Look{0xE740F31E,0x2E0EE322,0x31A0AA03,0,0x319FB192}
};

// Delights, s_f_x_pg_stripclubdancers_00 on a normal business night.
// Use only the compatible footwear category. Do not copy the performers'
// body, hair or makeup. The first set includes its removable skirt.
inline constexpr std::array delightsLooks{
    Look{0x0467553B,0x1B04FCFE,0x32ECC450,0x93347FF9,choker},
    Look{0x662D9BF7,0x191C995C,0x17CC80D4,0,choker},
    Look{0xE6FCBD28,0xB0B84E8B,0xEE231CC2},
    Look{0x43972F76,0xA75A80DF,0x11FE2CA2,0,0x5981B546},
    Look{0xA03B91F9,0xEB04F1EF,0x25D785A6,0,choker},
    Look{0xCBE81428,0x20C3C88C,0x118FDC27,0,choker},
    Look{0xA4894315,0x6028AE50,0xD4216AAC,0,choker},
    Look{0x712C4115,0x624A3D54,0xFC0A410F,0,choker}
};

constexpr std::span<const Look> collection(Venue id) {
    switch (id) {
    case Venue::Nine: return nineLooks;
    case Venue::Delights: return delightsLooks;
    case Venue::Hearts: return looks;
    default: return {};
    }
}
constexpr bool stageItem(u32 item) {
    if (item==0x4A3A9B7B || item==0x035822C8) return true;
    for (const auto& venue:venues)
        for (const auto& look:collection(venue.id)) if (look.contains(item)) return true;
    return false;
}

// Each performer's top is a stable WI look ID. Footwear, accessories and
// the number of pieces are not evidence of a contaminated WI02.
inline bool workTop(std::span<const Piece> pieces) {
    for (const auto& p:pieces)
        for (const auto& venue:venues)
            for (const auto& look:collection(venue.id))
                if (look.top==p.item()) return true;
    return false;
}

// AE src/vsu_undress.h:12-46. Only actual outer clothing can demonstrate
// a new choice. A new variant, accessory or pair of shoes is insufficient.
inline unsigned civilCoverage(const Piece& p) {
    switch (p.category) {
    case 0x1B3E549C: case 0xD0C4E8D3: case 0xC4F25EB5: // shirts
    case 0xB7174333: case 0x2530336D: case 0x1D36A415: // T-shirts
    case 0x3F50F104: case 0xCDC8E407: case 0xC18815D6: // tank tops
    case 0x690FFEE0: case 0x2CAA4535: case 0x332E92D8: // sweatshirts
    case 0x70D4BE6A: case 0x0818A780: case 0x7C3C43E7: // hoodies
    case 0xB82D0DBA: case 0xAD664D61: case 0x53D302D9: // jackets
    case 0xE06D30CE: case 0xECE2D351: case 0x9DEBFCC2: // coats
        return 1;
    case 0x1D4C528A: case 0xC9A23663: case 0xAED56539: // pants
    case 0x917311A8: case 0x49C12CE0: case 0xF5D208E9: // shorts
    case 0xA0E3AB7F: case 0xDAB87ACE: case 0xFC364CF7: // skirts
        return 2;
    case 0xE067789F: case 0xF6DA9DB6: case 0x98647411: // dresses
        return 3;
    }
    return 0;
}

inline bool civilChoice(std::span<const Piece> pieces) {
    unsigned coverage=0;
    for (const auto& p:pieces) {
        if (!p.item() || !p.variant || !p.category ||
            std::count_if(pieces.begin(),pieces.end(),[&](auto q){return q.item()==p.item();})!=1)
            return false;
        for (const auto& venue:venues)
            for (const auto& outfit:collection(venue.id))
                if (p.item()==outfit.top || p.item()==outfit.bottom || p.item()==outfit.overlay)
                    return false;
        coverage|=civilCoverage(p);
    }
    return coverage==3;
}

inline bool changedCivil(std::span<const Piece> worn,std::span<const Piece> failed,
                         std::span<const Piece> street) {
    if (!civilChoice(worn)) return false;
    for (const auto& p:worn)
        if (stageItem(p.item()) && std::find(street.begin(),street.end(),p)==street.end()) return false;
    return std::any_of(worn.begin(),worn.end(),[&](const Piece& p) {
        return civilCoverage(p) && std::none_of(failed.begin(),failed.end(),[&](const Piece& old) {
            return old.item()==p.item();
        });
    });
}

class Rotation {
public:
    explicit Rotation(u32 seed) : rng_(seed) {}
    void reset(u32 previous) { last_=previous; orders_={}; }
    void worn(const Look& look) { last_=look.top; }
    // Prepare a stable order once per visit. Probing a cold garment must
    // neither consume the whole bag nor redraw on each loading frame.
    std::vector<const Look*> reserves(Venue venue) {
        std::vector<const Look*> order;
        for (const auto& look:collection(venue)) order.push_back(&look);
        std::shuffle(order.begin(),order.end(),rng_);
        const auto last=std::find_if(order.begin(),order.end(),[&](auto p){return p->top==last_;});
        if (last!=order.end()) std::swap(*last,order.back());
        // Keep the original emergency set if nothing local can stream.
        if (!order.empty() && venue!=Venue::Hearts) order.push_back(&classic);
        return order;
    }
    const Look& draw(Venue venue=Venue::Hearts) {
        const auto options=collection(venue);
        if (options.empty()) return classic;
        auto& bag=orders_[venueIndex(venue)];
        // A visit elsewhere must not reset this club's remaining choices.
        // Record only the last successful garment in the story save.
        if (bag.empty() || (bag.size()==1 && options[bag.front()].top==last_)) {
            bag.resize(options.size());
            for (size_t i=0;i<options.size();++i) bag[i]=i;
            std::shuffle(bag.begin(),bag.end(),rng_);
        }
        if (bag.size()>1 && options[bag.back()].top==last_)
            std::swap(bag.front(),bag.back());
        const auto index=bag.back();
        bag.pop_back();
        return options[index];
    }
private:
    std::mt19937 rng_;
    std::array<std::vector<size_t>,venues.size()> orders_;
    u32 last_{};
};

inline bool wearing(std::span<const Piece> pieces, u32 item) {
    return item && std::any_of(pieces.begin(),pieces.end(),[item](auto& p) { return p.item()==item; });
}
enum Missing : u32 { Top=1, Bottom=2, Shoes=4, Layer=8 };
inline u32 missing(std::span<const Piece> worn,const Look& look) {
    return (wearing(worn,look.top)?0u:Top) | (wearing(worn,look.bottom)?0u:Bottom) |
           (wearing(worn,look.shoes)?0u:Shoes) | (look.overlay && !wearing(worn,look.overlay)?Layer:0u);
}
inline bool basePresent(std::span<const Piece> worn, const Look& look) {
    return !(missing(worn,look)&(Top|Bottom|Shoes));
}
inline bool matches(std::span<const Piece> worn, const Look& look, bool layered) {
    return basePresent(worn,look) && (!look.overlay || wearing(worn,look.overlay)==layered);
}
inline const Look* identify(std::span<const Piece> worn) {
    for (const auto& venue:venues)
        for (const auto& look:collection(venue.id)) if (basePresent(worn,look)) return &look;
    return nullptr;
}
inline bool inCostume(std::span<const Piece> worn,bool requireLayer=true) {
    const auto* look=identify(worn);
    return look && (!requireLayer || !look->overlay || wearing(worn,look->overlay));
}
inline bool originalPresent(std::span<const Piece> worn, std::span<const Piece> street) {
    if (street.empty()) return false;
    for (const auto& p:street) {
        if (std::find(worn.begin(),worn.end(),p)==worn.end() ||
            std::count_if(worn.begin(),worn.end(),[&](auto q){return q.item()==p.item();})!=1) return false;
    }
    for (const auto& p:worn) if (stageItem(p.item()) && !wearing(street,p.item())) return false;
    return true;
}

// Only repair from the captured civil pieces and WI's own residuals.
// A variant mismatch (including a reconstructed LOD) proves neither a
// missing item nor a successful restore. Never replace a player's new look.
inline bool repairable(std::span<const Piece> worn,std::span<const Piece> street) {
    if (worn.empty() || street.empty()) return false;
    for (const auto& p:worn) {
        if (std::count_if(worn.begin(),worn.end(),[&](auto q){return p.item()==q.item();})!=1)
            return false;
        if (std::find(street.begin(),street.end(),p)!=street.end()) continue;
        if (!stageItem(p.item()) || wearing(street,p.item())) return false;
    }
    return true;
}

inline bool sameInventory(std::span<const Piece> a,std::span<const Piece> b) {
    return std::is_permutation(a.begin(),a.end(),b.begin(),b.end());
}
// AE src/ae/game/wardrobe.inl, resolve(): byte 10 of a reconstructed
// AePiece is 0x0F. Only that provisional variant may resolve, for the
// same complete key (including pack) and category, before the WI02 write.
inline bool resolvedCivil(std::span<const Piece> before,std::span<const Piece> worn) {
    if (before.size()!=worn.size()) return false;
    const auto provisional=[](const Piece& p) { return ((p.variant>>16)&0xffu)==0x0fu; };
    bool changed=false;
    for (const auto& source:before) {
        const auto it=std::find_if(worn.begin(),worn.end(),[&](const Piece& part) {
            return part.key==source.key && part.category==source.category;
        });
        if (it==worn.end()) return false;
        if (it->variant==source.variant) continue;
        if (!provisional(source) || provisional(*it)) return false;
        changed=true;
    }
    return changed;
}

// Prepared means the return outfit is durable, even if the provider is busy.
// A partial read is never a confirmation. The host compares the current
// inventory with the one civil snapshot and the submitted look before repair.
enum class Change { Preparing, Prepared, Submitted };
enum class Action { Capture, Prepare, Apply, Wait, Confirm, Reject };
inline Action decide(Change change,bool entering,u64 model,const Save& save,
                     const std::vector<Piece>& street,const std::vector<Piece>& worn,const Look& look) {
    if (!model || !save.invited()) return Action::Reject;
    if (!entering || change!=Change::Preparing) {
        if (street.empty() || save.model!=model || save.street!=street) return Action::Reject;
    } else if (save.recovering()) return Action::Reject;
    if (worn.empty()) return Action::Wait;
    if (entering && change==Change::Preparing && workTop(worn)) return Action::Reject;
    if (!entering && originalPresent(worn,street)) return Action::Confirm;
    if (change==Change::Submitted)
        return entering && matches(worn,look,true)?Action::Confirm:Action::Wait;
    if (entering && !sameInventory(street,worn)) {
        if (change==Change::Preparing && (street.empty() || resolvedCivil(street,worn)))
            return Action::Capture;
        return Action::Reject;
    }
    return change==Change::Preparing?Action::Prepare:Action::Apply;
}
}
