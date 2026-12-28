#pragma once

#include "core/Shift.hpp"
#include "core/Timing.hpp"
#include "core/Appointment.hpp"
#include "host/ClubWorld.hpp"
#include "host/Approach.hpp"
#include "host/Arrival.hpp"
#include "host/Meeting.hpp"
#include "host/Rest.hpp"
#include "provider/Offer.hpp"
#include "host/Phone.hpp"
#include "host/Prompts.hpp"
#include "host/Wardrobe.hpp"

namespace wi::host {
enum class Talk { None, Menu, Flirt, MoreFlirt, Talking, Asking, Answering };
struct Conversation {
    Talk phase{};
    Person partner{};
    Activity offer{};
    u32 elapsed{};
    bool yes{};
    u32 floorIndex{};
    u32 dialogue{},spoken{};
    std::optional<u32> quote{};
};

class Controller {
public:
    Controller(Services& svc,Settings cfg,Text& text,u32 seed,
               std::span<const club::DanceFloor> floors={});
    void tick(AeRuntimeEntry entry,AeOnlygramEntry phoneEntry);
    void shutdown();
    const Shift& shift() const { return job_; }
private:
    Services& svc_;
    const Settings defaults_;
    Settings cfg_;
    Text& text_;
    std::mt19937 dialogue_;
    Shift job_;
    WalletReceipt receipt_{};
    provider::Client client_;
    Arrival arrival_;
    Journal journal_;
    Phone phone_;
    Prompts prompts_;
    wardrobe::Rotation rack_;
    Wardrobe closet_;
    // Hold the same two-cell wearer and immutable WI02 until the recovery
    // has committed, including the gap between retries after leaving work.
    struct CivilRecovery {
        Person owner{};
        std::vector<Piece> street;
        RestoreStats stats{};
        std::string_view path{};
        bool warned{}, replaced{}, conflict{}, retiring{};
        // Two bounded automatic batches at most. After that, observe
        // only. An unrelated outfit needs an explicit, fresh acceptance.
        u32 failures{}, reads{}, since{}, next{};
        bool manual{}, shown{};
        std::optional<std::vector<Piece>> refused;
        std::vector<Piece> observed;
        void invalidate() { reads=next=0; observed.clear(); }
        void finish(std::string_view outcome);
    } civil_;
    ClubWorld club_;
    Approach approach_;
    std::span<const club::DanceFloor> floors_;
    u32 pairIndex_{};
    PlayClock clock_;
    u32 noticeRetry_{};
    Meeting meeting_;
    using Phase=meeting::Phase;
    meeting::Appointment task_;
    // One anonymous outcome per seated trial, including local cancellation.
    // No actor, request, save, place or ticket identifiers are retained.
    struct TrialTrace {
        bool active{},pre{},held{};
        u32 start{},elapsed{},stages{},release{},rawStage{},rawReason{},stage{},reason{};
        meeting::ReturnFrame last{};
        u32 outfit{};
        std::string_view cause{};
        void sample(const provider::Sample& reply);
        void finish(std::string_view why,std::string_view destination);
    } trial_;
    u32 gameTime_{},technicalNow_{},technicalDt_{};
    bool sampledTime_{},suspended_{};
    std::optional<u32> lostPlay_;
    std::vector<AeActor> permitted_;
    int marker_{};
    bool meetingBlocked_{};
    World world_{};
    Save save_{};
    Cast cast_{};
    Person dancer_{},recent_{};
    Conversation chat_{};
    u64 generation_{};
    AeStatus lastDiagnostic_{};
    u32 dt_{},scan_{},quiet_{},recentMs_{},diagnose_{},retryDress_{},recoat_{},verifyMs_{},sceneWait_{};
    bool loaded_{},toldSave_{},toldBridge_{},stopSent_{},returnAfterDrain_{};
    bool draining_{},switched_{},outerOff_{},layerSubmitted_{},recoatSubmitted_{};
    bool appsReady_{};
    Venue greeted_{};
    u32 doorMs_{};
    u32 spaceProbeMs_{},surveyPlace_{},drainMs_{},layerWait_{};
    u32 language_{};

    void loadWorld(u64 generation);
    bool awaitingLead() const;
    bool suspendWork(bool stopped);
    void clearTalk();
    bool report(std::string_view key) const;
    void rest(PhoneState phone);
    void exhaustion(PhoneState phone);
    void line(std::string_view group,int ms=3200);
    bool available() const;
    void idle();
    void desk();
    bool startOutfit();
    void startShift();
    bool registerVisit();
    void counter();
    void objective(bool show);
    bool appointment(bool ready,bool phoneFree=true);
    bool boothExit();
    void appointmentDress(Dress result);
    void endAppointment(bool notify,std::string_view reason={});
    void appointmentScript();
    void appointmentStart();
    void appointmentScene(bool phoneFree);
    void appointmentReturn(bool phoneFree);
    void lapClock(u32 seconds);
    void appointmentPaid(Credit money, Payment state);
    bool atDesk() const;
    void clothes();
    void manualRecovery(PhoneState phone);
    void close(bool voluntarily);
    void leaveBooth();
    bool guestOk(Person who,float range=3.0f) const;
    std::optional<club::DanceSpot> pairSpot(Person who,bool acquired=false) const;
    u32 privateQuote() const;
    u32 extraQuote() const;
    void offer(Activity kind);
    void talk();
    void start(Activity kind,Person customer={});
    void active();
    bool maintainReservation();
    bool updateOccupants(Activity kind,Person customer,const AeStatus& status);
    void progress(const provider::Sample& sample);
    void finish(Stop reason);
    void returnToFloor(bool bringBack);
    void credit(Credit money);
    void paymentNotice(Credit money,Payment status);
    void verifyCredit(u32 elapsed);
    void cancelTicket(bool bringBack);
    bool drain();
};
}
