#pragma once
#include "provider/Client.hpp"
#include "content/Clubs.hpp"
#include "content/DanceFloor.hpp"

namespace wi::provider {
// The club supplies policy and survey data. Only the framework decides which
// destination is usable at execution time and how to move between locations.
struct Nearby {
    Person who;
    Point position;
    bool canYield{},stageRegular{};
};
using Census=std::vector<Nearby>;
std::vector<AeActor> permitted(Activity kind,const Census& people,Person player,Person guest);
bool offersPole(const club::Layout& site,Point player,const Census& people);

class Offer {
public:
    Offer(const club::Layout& site,Activity kind,Person player,Person guest,
          Pose origin,const Census& people,u32 threshold,
          const std::optional<club::DanceSpot>& spot={});
    AeRequest request() const &;
    AeRequest request() const &&=delete;
    bool valid() const;
private:
    AeRequest header_{};
    std::vector<AePlace> places_;
    std::vector<AeStep> steps_;
    std::vector<AeActor> occupants_;
};
}
