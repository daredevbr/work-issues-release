#pragma once

#include "host/Platform.hpp"
#include "provider/Client.hpp"
#include "content/Wardrobe.hpp"

namespace wi::host {
enum class Dress { Idle, Pending, Dressed, Restored, Failed, SaveFailed };

// Cooperative, never sleeps. Remember clothes before changing anything.
// Recovery is retryable and survives an ordinary story save made on duty.
class Wardrobe {
public:
    bool stage(const World& w,const Save& save,const provider::Client& api,wardrobe::Rotation& rack);
    void restore(Person who,const Save& save,u64 generation);
    Dress tick(u32 dt,const World& w,Save& save,const Services& services,const provider::Client& api,bool diagnostics);
    bool busy() const { return bool(actor_); }
    bool entering() const { return busy() && stage_; }
    Venue venue() const { return venue_; }
    void reset();
    static std::optional<std::vector<Piece>> read(const provider::Client& api,Person actor);
    const wardrobe::Look& look() const { return *look_; }
    bool layer(const provider::Client& api,Person actor,bool wear) const;
    bool verify(const provider::Client& api,Person actor,bool layered=true) const;
private:
    Person actor_{};
    u64 generation_{};
    Venue venue_{};
    bool stage_{},requested_{},applied_{};
    u32 elapsed_{},next_{},tries_{},traceAt_{};
    const wardrobe::Look* look_=&wardrobe::classic;
    Piece necklace_{};
    std::vector<Piece> before_,target_;
    void select(const wardrobe::Look& look);
    void requestCatalog(const club::Layout& site,const wardrobe::Look& look);
    void warmRecovery(const Services& services,const provider::Client& api);
    Dress end(Dress result);
};
}
