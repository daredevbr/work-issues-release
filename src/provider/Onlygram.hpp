#pragma once
#include "core/Types.hpp"
#include <ae/onlygram.h>

namespace wi::provider {
// The phone borrows the script's scene connection. No second open(), no
// cross-thread callbacks, no names or screen pointers retained by the provider.
class Onlygram {
public:
    bool bind(AeOnlygramEntry entry,u64 handle);
    void detach(bool canCall);
    bool connected() const { return handle_ && api_.present; }
    int present(const AeOgView& view,AeOgEvent& event);
    bool leave(u64 visit,u64 page,AeOgExit mode);
    void withdraw();
    u64 epoch() const { return epoch_; }
private:
    AeOnlygramEntry entry_{};
    AeOnlygram api_{};
    u64 handle_{},epoch_{};
    bool published_{};
};
}
