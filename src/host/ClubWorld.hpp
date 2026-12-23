#pragma once
#include "host/Platform.hpp"
#include "provider/Offer.hpp"
#include "content/Models.hpp"
#include <string_view>
#include <vector>

namespace wi::host {
struct Cast {
    Person desk{}, guest{}, dancer{};
    bool pole{};
};
// Aggregate only. The framework owns which seat is free and how to clear it.
struct CrowdCounts {
    size_t nearby{},otherInterior{},protectedRole{},unsafe{};
};
class ClubWorld {
public:
    // A successful inside sample pins every query in this tick to one venue.
    const club::Layout& site() const { return *layout_; }
    World sample(const Services& services,const Readback& save,bool needPartner);
    static Access access(const club::Layout& site);
    Cast find(const World& w,const Settings& cfg,Person declined={});
    std::string_view customerIssue(const World& w,Person guest,bool menOnly,float range) const;
    bool customer(const World& w,Person guest,bool menOnly,float range) const {
        return customerIssue(w,guest,menOnly,range).empty();
    }
    bool keep(Person guest);
    void release();
    void forget() { held_={}; }
    bool receptionist(const World& w,Person staff) const;
    bool performer(const World& w,Person dancer) const;
    provider::Census candidates(const World& w,CrowdCounts* counts=nullptr) const;
    bool inside(Person person) const;
    void describe(const World& w) const;
private:
    const club::Layout* layout_{};
    int interior_{};
    Ped partner_{};
    Person held_{};
    std::vector<Person> nearby(Person me) const;

};
}
