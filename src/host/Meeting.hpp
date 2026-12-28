#pragma once
#include "core/Meeting.hpp"
#include "host/ClubWorld.hpp"

namespace wi::host {
enum class MeetingState { Idle,Loading,Waiting,Ready,Blocked };

// Script-fiber only. One live request per Controller. No native calls from
// the destructor, and no grant of a scene until a real actor is identified.
class Meeting {
public:
    Meeting()=default;
    Meeting(const Meeting&)=delete;
    Meeting& operator=(const Meeting&)=delete;
    static constexpr const club::Layout& site() { return meeting::site; }
    Person guest() const { return retiring_ || !introduced_ ? Person{} : bound_.actor; }
    MeetingState tick(const ClubWorld&,const World&,const Settings&,bool eligible,u32 technicalNow);
    bool valid(const ClubWorld&,const World&,const Settings&,
               Activity kind=Activity::None,bool atDestination=false,
               std::optional<u32> placeId={},std::span<const AeActor> allowed={}) const;
    // Evidence for *waiting* during a booked transfer only, never for play.
    bool awaitingArrival(const ClubWorld&,const World&,const Settings&,u32 seat,
                         std::span<const AeActor>) const;
    bool transferring(const ClubWorld&,const World&,const Settings&,
                      std::span<const AeActor> allowed={}) const;
    // While AE owns both bodies only check the binding and safety vetoes.
    // No inference about a destination or permission to move either actor.
    meeting::ReturnFrame retained(const World&,const Settings&) const;
    meeting::ReturnFrame returning(const World&,const Settings&,u32 seat,
                                   std::span<const AeActor> allowed) const;
    bool bringBack(const ClubWorld&,const World&,const Settings&,meeting::ReturnTrip&,
                   std::span<const AeActor> allowed) const;
    bool reunited(const ClubWorld&,const World&,const Settings&) const;
    bool canRestore(const World&) const;
    bool playerInSound(const World&) const;
    bool canLeaveBooth(const ClubWorld&,const World&,const Settings&) const;
    void depart(u64 generation);
    void release(u64 generation,bool shutdown=false);
    void drain(u64 generation);
private:
    bool presentPair(const ClubWorld&,const World&,const Settings&) const;
    meeting::Binding bound_{};
    u32 started_{},request_{};
    bool streaming_{},retiring_{},blocked_{},revealed_{},introduced_{};
    std::optional<u32> leaving_;
    void unload();
    void dropRequest();
    MeetingState block(u64 generation);
};
}
