#pragma once

#include "host/Platform.hpp"
#include "provider/Client.hpp"
#include "content/Wardrobe.hpp"

namespace wi::host {
enum class Dress { Idle, Pending, Dressed, Restored, Failed, SaveFailed, NotReady, Incomplete, ResidualTop };
struct RestoreStats {
    u32 reads{}, gaps{}, divergent{}, actions{}, foreign{}, empty{}, refills{};
    std::string_view first{};
    std::optional<std::vector<Piece>> last; // In memory, never logged or persisted.
    void block(std::string_view why) { if (first.empty()) first=why; }
};

// Cooperative, never sleeps. Remember clothes before changing anything.
// Recovery is retryable and survives an ordinary story save made on duty.
class Wardrobe {
public:
    bool stage(const World& w,const Save& save,const provider::Client& api,wardrobe::Rotation& rack);
    void restore(Person who,const Save& save,u64 generation);
    Dress tick(u32 dt,const World& w,Save& save,const Services& services,const provider::Client& api,bool diagnostics,
               RestoreStats* stats=nullptr);
    void pauseRestore();
    bool busy() const { return bool(actor_); }
    bool entering() const { return busy() && stage_; }
    Venue venue() const { return venue_; }
    u32 missing() const { return missing_; }
    void reset();
    static std::optional<std::vector<Piece>> read(const provider::Client& api,Person actor);
    const wardrobe::Look& look() const { return *look_; }
    bool layer(const provider::Client& api,Person actor,bool wear) const;
    bool verify(const provider::Client& api,Person actor,bool layered=true) const;
    Dress check(const provider::Client& api,Person actor,bool layered=true) const;
private:
    Person actor_{},dressed_{};
    u64 generation_{};
    Venue venue_{};
    bool stage_{},requested_{},civilSeen_{},complete_{};
    wardrobe::Change change_{};
    u32 elapsed_{},next_{},traceAt_{};
    const wardrobe::Look* look_=&wardrobe::classic;
    std::vector<const wardrobe::Look*> reserves_;
    size_t reserveIndex_{};
    std::vector<Piece> before_,target_,partial_;
    u32 applications_{},submittedAt_{},missing_{};
    u32 civilReads_{},civilAt_{},emptyAt_{},emptyReads_{},trims_{},refills_{};
    bool leftover(const Piece& part) const;
    Dress emptyInventory(const Save& save,const provider::Client& api,RestoreStats* stats);
    Venue civilVenue_{};
    bool assisted_{};
    const wardrobe::Look* replaced_{};
    void select(const wardrobe::Look& look);
    void requestCatalog(const club::Layout& site,const wardrobe::Look& look);
    void warmRecovery(const Services& services,const provider::Client& api);
    bool ours(std::span<const Piece> worn) const;
    Dress end(Dress result);
};
}
