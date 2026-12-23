#pragma once

#include "core/Shift.hpp"
#include "host/ClubWorld.hpp"
#include "provider/Offer.hpp"
#include "host/Phone.hpp"
#include "host/Prompts.hpp"
#include "host/Wardrobe.hpp"

namespace wi::host {
enum class Talk { None, Menu, Flirt, Asking, Answering };
struct Conversation {
    Talk phase{};
    Person partner{};
    Activity offer{};
    u32 elapsed{};
    bool yes{};
};

class Controller {
public:
    Controller(Services& svc,Settings cfg,Text& text,u32 seed);
    void tick();
    void shutdown();
    const Shift& shift() const { return job_; }
private:
    Services& svc_;
    const Settings cfg_;
    Text& text_;
    std::mt19937 dialogue_;
    Shift job_;
    WalletReceipt receipt_{};
    provider::Client client_;
    Journal journal_;
    Phone phone_;
    Prompts prompts_;
    wardrobe::Rotation rack_;
    Wardrobe closet_;
    ClubWorld club_;
    PlayClock clock_;
    World world_{};
    Save save_{};
    Cast cast_{};
    Person dancer_{},recent_{};
    Conversation chat_{};
    u64 generation_{};
    AeStatus lastDiagnostic_{};
    u32 dt_{},scan_{},quiet_{},recentMs_{},diagnose_{},retryDress_{},recoat_{},verifyMs_{},sceneWait_{};
    bool loaded_{},toldSave_{},toldBridge_{},stopSent_{},returnAfterDrain_{};
    bool draining_{},switched_{},outerOff_{};
    bool appsReady_{};
    Venue greeted_{};
    u32 doorMs_{};
    u32 spaceProbeMs_{},surveyPlace_{},drainMs_{},layerWait_{};
    u32 language_{};

    void loadWorld(u64 generation);
    void clearTalk();
    void report(std::string_view key) const;
    void line(std::string_view group,int ms=3200);
    bool available() const;
    void idle();
    void desk();
    bool atDesk() const;
    void clothes();
    void close(bool voluntarily);
    void leaveBooth();
    bool guestOk(Person who,float range=3.0f) const;
    void offer(Activity kind);
    void talk();
    void start(Activity kind,Person customer={});
    void active();
    bool maintainReservation();
    void updateOccupants(Activity kind,Person customer,const AeStatus& status);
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
