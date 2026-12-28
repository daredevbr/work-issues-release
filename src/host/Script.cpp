#include "host/Controller.hpp"
#include <stdexcept>
#include <filesystem>

// Capability marker for the shared Onlygram. It is never an entry point for
// issuing commands, and the consumer owns no VISE home-grid registration.
extern "C" __declspec(dllexport) void WorkIssuesOnlygramV1() noexcept {}

bool wi::host::Prompts::focused() {
    DWORD process{};
    return GetWindowThreadProcessId(GetForegroundWindow(),&process)!=0 && process==GetCurrentProcessId();
}
bool wi::host::Prompts::keyboardAction() {
    return focused() && (GetAsyncKeyState('U')&0x8000);
}

namespace {
HMODULE module{};
std::filesystem::path resources() {
    std::wstring path(32768,L'\0');
    const DWORD len=GetModuleFileNameW(module,path.data(),static_cast<DWORD>(path.size()));
    if (len==0 || len>=path.size()) throw std::runtime_error("Cannot locate WorkIssues.asi");
    path.resize(len);
    return std::filesystem::path(path).parent_path()/L"WorkIssues";
}
void scriptMain() {
    using namespace wi;
    using namespace wi::host;
    try {
        const u32 running=getGameVersion();
        if (running!=club::build) {
            log("Unsupported GTA VI build "+std::to_string(running)+". Expected Scarlett 1.0.2.1.");
            return;
        }
        Services services;
        while (!services.connect()) WAIT(250);
        // Subscribe before parsing optional files or connecting to the scene provider.
        const auto initial=services.load();
        services.subscribeJobs();
        services.lastLook(initial.generation);
        services.introduction(initial.generation);
        const auto root=resources();
        const auto cfg=loadSettings(root/L"WorkIssues.ini");
        Text text(root/L"locales");
        Controller ctl(services,cfg,text,GetTickCount()^GetCurrentProcessId(),club::danceFloors());
        log(WI_VERSION " ready. VISE GameUI v1, waiting for Lucia and story conditions.");
        try {
            for (;;) {
                const auto provider=GetModuleHandleW(AE_MODULE);
                ctl.tick(proc<AeRuntimeEntry>(provider,AE_ENTRY),proc<AeOnlygramEntry>(provider,AE_OG_ENTRY));
                WAIT(0);
            }
        } catch (...) {
            ctl.shutdown();
            throw;
        }
    } catch (const std::exception& error) {
        log(std::string("Stopped: ")+error.what());
    }
}
}
BOOL APIENTRY DllMain(HMODULE handle,DWORD reason,LPVOID reserved) {
    if (reason==DLL_PROCESS_ATTACH) {
        module=handle;
        DisableThreadLibraryCalls(handle);
        scriptRegister(handle,scriptMain);
    } else if (reason==DLL_PROCESS_DETACH && !reserved) scriptUnregister(handle);
    return TRUE;
}
