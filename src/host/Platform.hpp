#pragma once

// Use the host's own script fiber for all gameplay calls. The DLL entry point
// only registers the fiber and never makes a native call.
#include "host/WorldQuery.hpp"
#include <vise/game_ui.hpp>
#include <vise_natives.hpp>
#include "content/Clubs.hpp"
#include "core/Career.hpp"
#include "core/WorkPreferences.hpp"
#include "core/Save.hpp"
#include <string>

namespace wi::host {
namespace n = ::vise::natives;
using vh::invoke;
using UI = vise_gameui_api_v1;
inline Ped ped(Person who) { return {who.a,who.b}; }
inline Point point(Vector3 p) { return {p.x,p.y,p.z}; }
inline Vector3 vector(Point p) { return {p.x,p.y,p.z,0}; }
inline Point position(Person who) { return point(nat::getEntityCoords(ped(who))); }
inline Pose pose(Person who) { return {position(who),nat::getEntityHeading(ped(who))}; }
inline Person identity(Ped p) {
    if (!p.valid() || !nat::doesEntityExist(p)) return {};
    return {p.a,p.b,nat::getEntityModel(p)};
}
inline bool same(Person who) { return who && identity(ped(who))==who; }
inline bool alive(Person who) {
    return same(who) && nat::isPedHuman(ped(who)) && !nat::isPedDeadOrDying(ped(who));
}
inline void log(const std::string& message) { logLine(("[Work Issues] "+message).c_str()); }
template<typename Fn> Fn proc(HMODULE module, const char* name) {
    const auto p=module ? GetProcAddress(module,name) : nullptr;
    Fn fn{};
    static_assert(sizeof(p)==sizeof(fn));
    std::memcpy(&fn,&p,sizeof(p));
    return fn;
}

struct Wallet {
    Money (*get)(int){};
    BOOL (*deposit)(int,Money){};
    Money read() const { return get ? get(0) : -1; }
    bool add(Money amount) const { return deposit && deposit(0,amount)!=FALSE; }
};

enum class PhoneState : int { Unavailable=-1, Closed=0, Open=1 };

class Services {
public:
    // The wardrobe state machine samples these on the script fiber. Keeping
    // the native boundary here lets the same code run against recorded frames.
    static bool wearerAlive(Person actor);
    static bool wearerReady(Person actor);
    static void outfitLog(const std::string& message);
    UI ui{};
    Wallet wallet{};
    u32 (*subtitle)(const char*,int){};
    bool connect();
    Readback load() const;
    bool store(u64 generation,const Save& s) const;
    std::optional<Introduction> introduction(u64 generation) const;
    bool storeIntroduction(u64 generation,Introduction value) const;
    void subscribeJobs() const;
    std::optional<Profession> profession(u64 generation,bool& legacy) const;
    bool storeProfession(u64 generation,const Profession& state) const;
    std::optional<WorkPreferences> options(u64 generation) const;
    bool storeOptions(u64 generation,const WorkPreferences& options) const;
    u32 lastLook(u64 generation) const;
    bool rememberLook(u64 generation,u32 top) const;
    bool notice(int type,const std::string& title,const std::string& body,
                float seconds=4.0f,u64 icon=0) const;
    void say(const std::string& line,int ms=3200) const;
    // The VISE UI returns a message id but no visible-until query. Track
    // successful WI submissions locally, without cancelling anyone's HUD.
    void advanceMessages(u32 dt) { messageMs_=messageMs_>dt?messageMs_-dt:0; }
    bool messageActive() const { return messageMs_!=0; }
    void clearMessageClock() { messageMs_=0; }
    PhoneState phoneState() const;
    bool mission() const;
private:
    mutable u32 messageMs_{};
    void messageFor(u32 ms) const { if (ms>messageMs_) messageMs_=ms; }
};
}
