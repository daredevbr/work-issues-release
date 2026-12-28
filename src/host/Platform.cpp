#include "host/Platform.hpp"

namespace wi::host {
bool Services::wearerAlive(Person actor) { return alive(actor); }
bool Services::wearerReady(Person actor) { return nat::isPedReadyToRender(ped(actor)); }
void Services::outfitLog(const std::string& message) { log(message); }

namespace {
// Independent of the WI02 recovery record. An older release ignores this key.
constexpr char lookKey[]="WorkIssuesLook1";
constexpr char careerKey[]="WorkIssuesJobs1";
constexpr char professionKey[]="WorkIssuesJobs2";
constexpr char legacyOptionsKey[]="WorkIssuesPrefs1";
constexpr char optionsKey[]="WorkIssuesPrefs2";
constexpr char introKey[]="WorkIssuesOnlygram1";

// Only present=0 with no bytes is an absent record. Unknown names, stale
// generations and present but empty blobs must never trigger migration.
std::optional<std::string> jobRecord(const UI& ui,const char* key,u64 generation) {
    u64 actual{};
    char bytes[4096]{};
    u32 count{};
    int present=-1;
    if (ui.save_data_get(ui.ctx,key,&actual,bytes,sizeof(bytes),&count,&present)!=VISE_OK ||
        !generation || actual!=generation || count>sizeof(bytes)) return {};
    if (present==0 && !count) return std::string{};
    if (present!=1 || !count) return {};
    return std::string(bytes,count);
}
}
bool Services::connect() {
    using GetUI=int (VISE_CALL*)(void*,u32);
    const auto getUI=proc<GetUI>(GetModuleHandleW(L"vise_core.dll"),"vise_core_get_gameui_api");
    // VISE copies only a prefix on each query. Never reuse the tail of an
    // unavailable reply. Save access is the last mandatory slot of v1.
    UI candidate{};
    constexpr auto required=offsetof(UI,save_data_set)+sizeof(UI::save_data_set);
    if (!getUI || !getUI(&candidate,sizeof(candidate)) ||
        candidate.size<required || candidate.size>sizeof(candidate) ||
        candidate.version!=VISE_GAMEUI_API_VERSION || !candidate.ctx || !candidate.available ||
        !candidate.save_data_get || !candidate.save_data_set || !candidate.mission_flag_get ||
        !candidate.group_show || !candidate.group_poll || !candidate.group_close ||
        !candidate.prompt_show || !candidate.prompt_pressed || !candidate.prompt_hide ||
        !candidate.notice_show || !candidate.phone_is_open) return false;
    const HMODULE vh=GetModuleHandleW(L"ViceHook.dll");
    wallet.get=proc<decltype(wallet.get)>(vh,"moneyGet");
    wallet.deposit=proc<decltype(wallet.deposit)>(vh,"moneyAdd");
    if (!wallet.get || !wallet.deposit) return false;
    subtitle=proc<decltype(subtitle)>(vh,"hudSubtitle");
    ui=candidate;
    return true;
}

Readback Services::load() const {
    // Register the save name on the first tick, before any story save is read.
    Readback record{};
    char bytes[4096];
    u32 count{};
    int present=-1;
    if (ui.save_data_get(ui.ctx,"WorkIssues",&record.generation,bytes,sizeof(bytes),
                         &count,&present)!=VISE_OK || count>sizeof(bytes) || present<0) return record;
    if (present) {
        auto result=decode(std::string_view(bytes,count));
        if (!result) return record;
        record.save=std::move(*result);
    }
    record.known=true;
    return record;
}

bool Services::store(u64 generation,const Save& save) const {
    const auto data=encode(save);
    if (data.empty() || ui.save_data_set(ui.ctx,"WorkIssues",generation,data.data(),
                                         static_cast<u32>(data.size()))!=VISE_OK) return false;
    const auto after=load();
    return after.known && after.generation==generation && after.save==save;
}

std::optional<Introduction> Services::introduction(u64 generation) const {
    u64 actual{};
    char bytes[16]{};
    u32 count{};
    int present=-1;
    if (ui.save_data_get(ui.ctx,introKey,&actual,bytes,sizeof(bytes),&count,&present)!=VISE_OK ||
        !generation || actual!=generation || present<0 || count>sizeof(bytes)) return {};
    if (!present && !count) return Introduction::Legacy;
    if (present!=1) return {};
    const std::string_view data(bytes,count);
    if (data=="WIO10") return Introduction::Waiting;
    if (data=="WIO11") return Introduction::Opened;
    return {}; // A future or damaged record must not be overwritten.
}
bool Services::storeIntroduction(u64 generation,Introduction value) const {
    if (!generation || value==Introduction::Legacy) return false;
    const char* record=value==Introduction::Opened?"WIO11":"WIO10";
    return ui.save_data_set(ui.ctx,introKey,generation,record,5)==VISE_OK &&
           introduction(generation)==value;
}
void Services::subscribeJobs() const {
    // Register both versions before the first story load. No writes or
    // migrations are allowed from a startup observation.
    jobRecord(ui,careerKey,0);
    jobRecord(ui,professionKey,0);
    jobRecord(ui,legacyOptionsKey,0);
    jobRecord(ui,optionsKey,0);
}
std::optional<Profession> Services::profession(u64 generation,bool& legacy) const {
    legacy=false;
    const auto current=jobRecord(ui,professionKey,generation);
    if (!current) return {};
    if (!current->empty()) {
        legacy=current->starts_with("WIJ2");
        return decodeProfession(*current);
    }
    const auto previous=jobRecord(ui,careerKey,generation);
    if (!previous) return {};
    if (previous->empty()) return Profession{};
    const auto history=decodeCareer(*previous);
    if (!history) return {};
    const Profession migrated{*history};
    if (!storeProfession(generation,migrated)) return {};
    return migrated;
}
bool Services::storeProfession(u64 generation,const Profession& state) const {
    const auto bytes=encodeProfession(state);
    if (!generation || bytes.empty()) return false;
    const auto previous=jobRecord(ui,professionKey,generation);
    if (!previous || (!previous->empty() && !decodeProfession(*previous))) return false;
    if (*previous==bytes) return true; // A previous write lost only its readback.
    return ui.save_data_set(ui.ctx,professionKey,generation,bytes.data(),
        static_cast<u32>(bytes.size()))==VISE_OK && jobRecord(ui,professionKey,generation)==bytes;
}

std::optional<WorkPreferences> Services::options(u64 generation) const {
    const auto current=jobRecord(ui,optionsKey,generation);
    if (!current) return {};
    if (!current->empty()) {
        if (!current->starts_with("WIP2")) return {};
        return WorkPreferences::decode(*current);
    }
    const auto previous=jobRecord(ui,legacyOptionsKey,generation);
    if (!previous) return {};
    if (previous->empty()) return WorkPreferences{};
    if (!previous->starts_with("WIP1")) return {};
    return WorkPreferences::decode(*previous);
}
bool Services::storeOptions(u64 generation,const WorkPreferences& options) const {
    if (!this->options(generation)) return false;
    const auto bytes=options.encodeV2();
    return ui.save_data_set(ui.ctx,optionsKey,generation,bytes.data(),
        static_cast<u32>(bytes.size()))==VISE_OK && jobRecord(ui,optionsKey,generation)==bytes;
}

u32 Services::lastLook(u64 generation) const {
    u64 actual{};
    u32 top{},count{};
    int present=-1;
    if (ui.save_data_get(ui.ctx,lookKey,&actual,reinterpret_cast<char*>(&top),sizeof(top),
                         &count,&present)!=VISE_OK || present!=1 || actual!=generation ||
        count!=sizeof(top)) return 0;
    return top;
}
bool Services::rememberLook(u64 generation,u32 top) const {
    return top && ui.save_data_set(ui.ctx,lookKey,generation,reinterpret_cast<const char*>(&top),
                                   sizeof(top))==VISE_OK && lastLook(generation)==top;
}
bool Services::notice(int type,const std::string& title,const std::string& body,
                      float seconds,u64 icon) const {
    u32 handle{};
    if (ui.notice_show(ui.ctx,type,title.c_str(),body.c_str(),icon,seconds,
                       nullptr,0,&handle)!=VISE_OK) return false;
    messageFor(static_cast<u32>(seconds*1000.f));
    return true;
}
void Services::say(const std::string& line,int ms) const {
    if (subtitle && subtitle(line.c_str(),ms)) { messageFor(static_cast<u32>(ms)); return; }
    notice(VISE_GAMEUI_NOTICE_TIP,"",line,ms/1000.f);
}
PhoneState Services::phoneState() const {
    int open=0;
    if (ui.phone_is_open(ui.ctx,&open)!=VISE_OK) return PhoneState::Unavailable;
    return open ? PhoneState::Open : PhoneState::Closed;
}
bool Services::mission() const {
    int flag=1;
    return ui.mission_flag_get(ui.ctx,&flag)!=VISE_OK || flag!=0;
}
}
