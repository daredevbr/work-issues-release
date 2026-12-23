#include "host/Platform.hpp"

namespace wi::host {
namespace {
// Independent of the WI02 recovery record. An older release ignores this key.
constexpr char lookKey[]="WorkIssuesLook1";
constexpr char careerKey[]="WorkIssuesJobs1";
constexpr char optionsKey[]="WorkIssuesPrefs1";
constexpr char introKey[]="WorkIssuesOnlygram1";
}
bool Services::connect() {
    using GetUI=int (VISE_CALL*)(void*,u32);
    const auto getUI=proc<GetUI>(GetModuleHandleW(L"vise_core.dll"),"vise_core_get_gameui_api");
    if (!getUI || !getUI(&ui,sizeof(ui)) || !ui.ctx || !ui.available ||
        ui.version!=VISE_GAMEUI_API_VERSION ||
        ui.size<offsetof(UI,phone_is_open)+sizeof(ui.phone_is_open)) return false;
    const HMODULE vh=GetModuleHandleW(L"ViceHook.dll");
    wallet.get=proc<decltype(wallet.get)>(vh,"moneyGet");
    wallet.deposit=proc<decltype(wallet.deposit)>(vh,"moneyAdd");
    subtitle=proc<decltype(subtitle)>(vh,"hudSubtitle");
    return wallet.get && wallet.deposit && ui.save_data_get && ui.save_data_set &&
           ui.mission_flag_get && ui.group_show && ui.group_poll && ui.group_close &&
           ui.prompt_show && ui.prompt_pressed && ui.prompt_hide &&
           ui.notice_show && ui.phone_is_open;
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
std::optional<Career> Services::career(u64 generation) const {
    u64 actual{};
    char bytes[4096];
    u32 count{};
    int present=-1;
    if (ui.save_data_get(ui.ctx,careerKey,&actual,bytes,sizeof(bytes),&count,&present)!=VISE_OK ||
        actual!=generation || present<0 || count>sizeof(bytes)) return {};
    // An absent key is a new ledger, including when upgrading a WI02 save.
    // Unknown or malformed data must never be interpreted as zero totals.
    if (!present) return Career{};
    return decodeCareer(std::string_view(bytes,count));
}
bool Services::storeCareer(u64 generation,const Career& c) const {
    const auto data=encodeCareer(c);
    return !data.empty() && ui.save_data_set(ui.ctx,careerKey,generation,data.data(),
        static_cast<u32>(data.size()))==VISE_OK && career(generation)==c;
}

std::optional<WorkPreferences> Services::options(u64 generation) const {
    u64 actual{};
    char bytes[4096];
    u32 count{};
    int present=-1;
    if (ui.save_data_get(ui.ctx,optionsKey,&actual,bytes,sizeof(bytes),&count,&present)!=VISE_OK ||
        actual!=generation || present<0 || count>sizeof(bytes)) return {};
    if (!present) return WorkPreferences{};
    return WorkPreferences::decode(std::string_view(bytes,count));
}
bool Services::storeOptions(u64 generation,const WorkPreferences& options) const {
    const auto bytes=options.encode();
    return ui.save_data_set(ui.ctx,optionsKey,generation,bytes.data(),
        static_cast<u32>(bytes.size()))==VISE_OK && this->options(generation)==options;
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
    return ui.notice_show(ui.ctx,type,title.c_str(),body.c_str(),icon,seconds,
                          nullptr,0,&handle)==VISE_OK;
}
void Services::say(const std::string& line,int ms) const {
    if (subtitle && subtitle(line.c_str(),ms)) return;
    notice(VISE_GAMEUI_NOTICE_TIP,"",line,ms/1000.f);
}
bool Services::phoneOpen() const {
    int open=0;
    return ui.phone_is_open(ui.ctx,&open)==VISE_OK && open!=0;
}
bool Services::mission() const {
    int flag=1;
    return ui.mission_flag_get(ui.ctx,&flag)!=VISE_OK || flag!=0;
}
}
