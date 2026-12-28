#pragma once
#include "core/Save.hpp"
#include "provider/Onlygram.hpp"
#include <ae/runtime.h>
#ifdef WI_HAS_PAIR_DANCE
#include <ae/pair_dance.h>
#endif
#include <optional>
#include <span>
#include <vector>

namespace wi::provider {
constexpr AeActor actor(Person p) { return {p.a,p.b,p.model}; }
constexpr AePiece piece(Piece p) { return {p.key,p.variant,p.category}; }
constexpr bool sameReference(AeActor a,AeActor b) {
    return a.a==b.a && a.b==b.b;
}
constexpr bool sameActor(AeActor a,AeActor b) {
    return sameReference(a,b) && a.model==b.model;
}
bool eligibleOccupant(AeActor who,AeActor player,AeActor guest);
static_assert(AE_MAX_PIECES==maxPieces && sizeof(AeRuntime)==112);

enum class Connection { Absent, Incompatible, Loading, Busy, Ready, Conflict };
struct Sample {
    AeStatus status{};
    u32 elapsed{};              // new, confirmed milliseconds since the last observation
    // Local diagnostic only. Never use the unclassified reply to advance a job.
    u32 rawStage{},rawReason{};
    bool confirmed() const { return (status.signals & AE_CONFIRMED)!=0; }
    bool terminal() const { return status.stage==AE_FINISHED || status.stage==AE_INTERRUPTED; }
    bool voluntary() const {
        return confirmed() && status.reason==AE_VOLUNTARY && (status.signals & AE_END_PRESSED);
    }
};

// Each instance is bound to one script fiber and one save generation. Neither
// handles nor active tickets are persisted. The shared provider owns the world.
class Client {
public:
    Client()=default;
    Client(const Client&)=delete;
    Client& operator=(const Client&)=delete;
    Connection refresh(AeRuntimeEntry entry,u64 generation);
    bool bindPhone(AeOnlygramEntry entry) { return phone_.bind(entry,handle_); }
    Onlygram& phone() { return phone_; }
    Connection state() const { return state_; }
    bool connected() const { return handle_!=0; }
    bool idle() const { return connected() && !ticket_ && state_==Connection::Ready; }
    bool supportsPair() const { return connected() && pairSupport_; }
    bool held() const { return connected() && ticket_ && stage_==AE_HELD; }
    u64 ticket() const { return ticket_; }
    u64 generation() const { return generation_; }
    void disconnect();
    int start(AeRequest request,AeLanguage language,u32 mission=0);
    std::optional<Sample> observe();
    bool renew();
    bool command(AeCommand operation);
    bool cancel(bool restore) {
        return command(!restore ? AE_ABANDON : held() ? AE_RELEASE : AE_CANCEL);
    }
    bool occupants(std::span<const AeActor> allowed) const;
    bool dancing(Person player) const;
    std::optional<std::vector<Piece>> read(Person player) const;
    int prepare(Piece& part) const;
    int restoreEmpty(Person player,const Save& snapshot) const;
    int apply(Person player,std::span<const Piece> expected,std::span<const Piece> wear,
              std::span<const u32> remove) const;
private:
    Onlygram phone_;
    AeRuntimeEntry entry_{};
    AeRuntime api_{};
    Connection state_{Connection::Absent};
    u64 generation_{},handle_{},serial_{},activeRequest_{},ticket_{},elapsed_{},seen_{};
    u32 stage_{},kind_{},pairPlace_{};
    AeActor player_{},guest_{};
    bool registered_{},cancelled_{},pairSupport_{},missionTicket_{};
    bool setupWardrobe();
    std::optional<AeStatus> frameStatus_;
    std::optional<AeStatus> pollStatus();
    std::optional<AeStatus> takeStatus();
    void resetBinding(bool close);
};
}
