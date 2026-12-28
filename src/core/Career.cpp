#include "Career.hpp"
#include "Rest.hpp"
#include "Wire.hpp"

#include <algorithm>
#include <limits>

namespace wi {
namespace {
constexpr size_t recordSize=8+36*venues.size();
constexpr size_t professionSize=4+recordSize+8*sizeof(u32)+sizeof(u64)+sizeof(u32);
// WIJ2 used these eight bytes for a sleep observation. Never interpret it
// as work time. The high bit of WIJ3 marks a service without a valid clock.
constexpr u64 pendingClock=u64{1}<<63;
bool validWindow(const Profession& p) {
    return p.lastWork<=maxStoryMinute &&
           p.workedToday()==bool(p.lastWork || p.needsClock);
}
constexpr std::array reviewOrder{JobTask::Review6,JobTask::Review11,JobTask::Review16};
bool valid(const Totals& v) {
    return v.tips<=v.earned && v.clients<=v.services() &&
           (v.shifts || v==Totals{});
}
template<class T> void add(T& counter,T amount=1) {
    counter+=std::min(amount,std::numeric_limits<T>::max()-counter);
}
bool valid(const Profession& p) {
    if (p.audition>Audition::Passed || p.xp>76 || p.reviewed>p.xp/20 ||
        p.privateToday>4 || p.extrasToday>2 || (p.privateToday==4 && p.extrasToday==2) ||
        p.xp<p.privateToday+2*p.extrasToday || (!p.qualified() && p.xp) ||
        p.readCount>p.notifiedCount || p.notifiedCount>p.taskMessages()) return false;
    // One receipt bit per completed, payable mission. No payment authority
    // is ever restored by decoding these diagnostic bits.
    return p.unconfirmed<(1u<<(p.qualified()?1+p.reviewed:0));
}
u32 paymentBit(JobTask task) {
    switch (task) {
    case JobTask::AuditionExtra: return 1;
    case JobTask::Review6: return 2;
    case JobTask::Review11: return 4;
    case JobTask::Review16: return 8;
    default: return 0;
    }
}
u32 checksum(std::string_view bytes) {
    // FNV-1a detects accidental corruption of either the ledger or the job.
    u32 result=2166136261u;
    for (const char c:bytes) result=(result^static_cast<unsigned char>(c))*16777619u;
    return result;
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

std::string encodeProfession(const Profession& p) {
    using wire::append;
    if (!valid(p) || !validWindow(p)) return {};
    const auto ledger=encodeCareer(p.history);
    if (ledger.empty()) return {};
    std::string bytes="WIJ3";
    bytes+=ledger;
    append(bytes,p.xp);
    append(bytes,p.privateToday);
    append(bytes,p.extrasToday);
    append(bytes,static_cast<u32>(p.audition));
    append(bytes,p.reviewed);
    append(bytes,p.readCount);
    append(bytes,p.notifiedCount);
    append(bytes,p.unconfirmed);
    append(bytes,p.lastWork | (p.needsClock?pendingClock:0));
    append(bytes,checksum(bytes));
    return bytes;
}

std::optional<Profession> decodeProfession(std::string_view bytes) {
    using wire::read;
    const bool legacy=bytes.starts_with("WIJ2");
    if (bytes.size()!=professionSize || (!legacy && !bytes.starts_with("WIJ3"))) return {};
    const auto expected=checksum(bytes.substr(0,bytes.size()-sizeof(u32)));
    bytes.remove_prefix(4);
    const auto ledger=decodeCareer(bytes.substr(0,recordSize));
    if (!ledger) return {};
    bytes.remove_prefix(recordSize);
    Profession p{*ledger};
    p.xp=read<u32>(bytes);
    p.privateToday=read<u32>(bytes);
    p.extrasToday=read<u32>(bytes);
    p.audition=static_cast<Audition>(read<u32>(bytes));
    p.reviewed=read<u32>(bytes);
    p.readCount=read<u32>(bytes);
    p.notifiedCount=read<u32>(bytes);
    p.unconfirmed=read<u32>(bytes);
    const auto stamp=read<u64>(bytes);
    if (read<u32>(bytes)!=expected || !valid(p)) return {};
    if (!legacy) {
        p.lastWork=stamp & ~pendingClock;
        p.needsClock=bool(stamp & pendingClock);
        if (!validWindow(p)) return {};
    }
    return p;
}

JobTask Profession::pendingTask() const {
    if (audition==Audition::Private) return JobTask::AuditionPrivate;
    if (audition==Audition::Extra) return JobTask::AuditionExtra;
    if (qualified() && reviewed<reviewOrder.size() && pendingReviews()) return reviewOrder[reviewed];
    return JobTask::None;
}
Reception Profession::reception(Venue venue) const {
    if (qualified())
        return venue==Venue::Hearts && pendingReviews()?Reception::Review:Reception::Shift;
    if (audition==Audition::Private) return Reception::Dance;
    if (audition==Audition::Extra) return Reception::Extra;
    return venue==Venue::Hearts?Reception::Request:Reception::Directions;
}
bool Profession::requestAudition(Venue venue) {
    if (reception(venue)!=Reception::Request) return false;
    audition=Audition::Private;
    return true;
}
bool Profession::finishTask(JobTask task) {
    if (task==JobTask::None || pendingTask()!=task) return false;
    if (task==JobTask::AuditionPrivate) audition=Audition::Extra;
    else if (task==JobTask::AuditionExtra) audition=Audition::Passed;
    else ++reviewed;
    unconfirmed|=paymentBit(task);
    return true;
}
bool Profession::confirmPayment(JobTask task) {
    const auto bit=paymentBit(task);
    if (!(unconfirmed & bit)) return false;
    unconfirmed&=~bit;
    // Reopen this group's read receipt only once, in the same snapshot
    // as the payment confirmation. A reload only renders that snapshot.
    const auto group=task==JobTask::AuditionExtra?0u:
        task==JobTask::Review6?1u:task==JobTask::Review11?2u:3u;
    readCount=std::min(readCount,group);
    notifiedCount=std::min(notifiedCount,group);
    return true;
}
bool Profession::markTaskRead(u32 count) {
    if (count<=readCount || count>taskMessages()) return false;
    readCount=count;
    notifiedCount=std::max(count,notifiedCount);
    return true;
}
bool Profession::markTaskNotified() {
    if (!taskNotice()) return false;
    // One discreet notification covers all pending groups, including a
    // reply to an earlier review when later calls have already arrived.
    notifiedCount=taskMessages();
    return true;
}
void Profession::clearQuota() {
    privateToday=extrasToday=0;
    lastWork=0;
    needsClock=false;
}

bool Attendance::start(Career& career,Venue id) {
    const size_t i=venueIndex(id);
    if (working() || i>=venues.size() || !venues[i].active) return false;
    current_=i;
    add(career.clubs[i].shifts);
    return true;
}
bool Attendance::start(Profession& p,Venue id) {
    return p.qualified() && start(p.history,id);
}
void Attendance::stop() {
    guests_.clear();
    current_=venues.size();
    shiftMoney_=0;
    lastService_=0;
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
bool Attendance::complete(Profession& p,Activity kind,Person guest,u64 token,u64 now) {
    if (!p.qualified() || p.exhausted() || token<=lastService_ ||
        !complete(p.history,kind,guest)) return false;
    lastService_=token;
    if (kind==Activity::Private) ++p.privateToday;
    else ++p.extrasToday;
    // Never shorten an existing window on clock reversal. If the clock is
    // unavailable, start the full interval at the first reliable reading.
    p.needsClock=!now || now>maxStoryMinute;
    if (!p.needsClock) p.lastWork=std::max(p.lastWork,now);
    p.xp=std::min(76u,p.xp+(kind==Activity::Private?1u:2u));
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
