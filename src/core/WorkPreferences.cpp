#include "WorkPreferences.hpp"
#include "Wire.hpp"

namespace wi {
std::string WorkPreferences::encode() const {
    std::string bytes="WIP1";
    wire::append(bytes,disabled_);
    wire::append(bytes,~disabled_);
    return bytes;
}

std::optional<WorkPreferences> WorkPreferences::decode(std::string_view bytes) {
    if (bytes.size()!=12 || !bytes.starts_with("WIP1")) return {};
    bytes.remove_prefix(4);
    const u32 disabled=wire::read<u32>(bytes);
    u32 known{};
    for (auto option:preferences) known|=static_cast<u32>(option);
    // A missing key is initialized by the host. A damaged or future record
    // must never be replaced by a fresh copy during a normal phone visit.
    if ((disabled & ~known) || wire::read<u32>(bytes)!=~disabled) return {};
    WorkPreferences options;
    options.disabled_=disabled;
    return options;
}
}
