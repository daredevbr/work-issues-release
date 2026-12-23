#include "provider/Onlygram.hpp"

namespace wi::provider {
bool Onlygram::bind(AeOnlygramEntry entry,u64 handle) {
    if (entry_!=entry) detach(false);
    if (!entry) return false;
    if (!api_.present) {
        AeOnlygram api{};
        if (entry(AE_OG_MAJOR,sizeof(api),&api)!=AE2_OK ||
            api.size<sizeof(api) || api.major!=AE_OG_MAJOR ||
            api.version!=AE_RUNTIME_VERSION || !api.present || !api.leave || !api.withdraw)
            return false;
        api_=api;
        entry_=entry;
    }
    if (handle_!=handle) {
        withdraw();
        handle_=handle;
        ++epoch_;
    }
    return true;
}

void Onlygram::withdraw() {
    if (published_ && connected()) api_.withdraw(handle_);
    published_=false;
}

void Onlygram::detach(bool canCall) {
    if (canCall) withdraw();
    if (handle_ || entry_) ++epoch_;
    published_=false;
    handle_=0;
    entry_=nullptr;
    api_={};
}

int Onlygram::present(const AeOgView& view,AeOgEvent& event) {
    event={};
    if (!connected()) return AE2_UNAVAILABLE;
    const auto rc=api_.present(handle_,&view,&event);
    if (rc==AE2_OK) published_=true;
    return rc;
}

bool Onlygram::leave(u64 visit,u64 page,AeOgExit mode) {
    return published_ && connected() && visit && page &&
           api_.leave(handle_,visit,page,mode)==AE2_OK;
}
}
