#include "Career.hpp"
#include "Wire.hpp"

#include <algorithm>
#include <limits>

namespace wi {
namespace {
constexpr size_t recordSize=8+36*venues.size();
bool valid(const Totals& v) {
    return v.tips<=v.earned && v.clients<=v.services() &&
           (v.shifts || v==Totals{});
}
template<class T> void add(T& counter,T amount=1) {
    counter+=std::min(amount,std::numeric_limits<T>::max()-counter);
}
}

std::string encodeCareer(const Career& c) {
    using wire::append;
    std::string result="WIJ1";
    append(result,u32(c.read));
    for (size_t i=0;i<venues.size();++i) {
        const Totals& v=c.clubs[i];
        if (!valid(v)) return {};
        append(result,static_cast<u32>(venues[i].id));
        append(result,v.shifts);
        append(result,v.clients);
        append(result,v.privateDances);
        append(result,v.extras);
        append(result,v.earned);
        append(result,v.tips);
    }
    return result;
}

std::optional<Career> decodeCareer(std::string_view data) {
    using wire::read;
    if (data.size()!=recordSize || !data.starts_with("WIJ1")) return {};
    data.remove_prefix(4);
    const u32 flags=read<u32>(data);
    if (flags>1u) return {};
    Career c{bool(flags)};
    std::array<bool,venues.size()> seen{};
    for (size_t n=0;n<venues.size();++n) {
        const size_t i=venueIndex(static_cast<Venue>(read<u32>(data)));
        if (i>=seen.size() || seen[i]) return {};
        seen[i]=true;
        auto& v=c.clubs[i];
        v.shifts=read<u32>(data);
        v.clients=read<u32>(data);
        v.privateDances=read<u32>(data);
        v.extras=read<u32>(data);
        v.earned=read<u64>(data);
        v.tips=read<u64>(data);
        if (!valid(v)) return {};
    }
    return c;
}

bool Attendance::start(Career& career,Venue id) {
    const size_t i=venueIndex(id);
    if (working() || i>=venues.size() || !venues[i].active) return false;
    current_=i;
    add(career.clubs[i].shifts);
    return true;
}
void Attendance::stop() {
    guests_.clear();
    current_=venues.size();
    shiftMoney_=0;
}
bool Attendance::complete(Career& career,Activity service,Person guest) {
    if (!working() || !guest || (service!=Activity::Private && service!=Activity::Extra)) return false;
    auto& v=career.clubs[current_];
    add(service==Activity::Private?v.privateDances:v.extras);
    if (std::find(guests_.begin(),guests_.end(),guest)==guests_.end()) {
        guests_.push_back(guest);
        add(v.clients);
    }
    return true;
}
bool Attendance::deposit(Career& career,u32 dollars,u32 gratuity) {
    if (!working() || !dollars || gratuity>dollars) return false;
    auto& v=career.clubs[current_];
    // The fee and a simultaneous tip arrive as ONE credit.
    add(v.earned,u64(dollars));
    add(v.tips,u64(gratuity));
    add(shiftMoney_,u64(dollars));
    return true;
}
}
