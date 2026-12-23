#pragma once

#include "core/Types.hpp"
#include <ped_catalog_data.hpp>
#include <algorithm>
#include <string_view>

namespace wi::club {
enum class Role { Unknown, Guest, Dancer, Staff };

// The 1.0.2.1 catalog separates ambient adults, named characters, workers,
// missions and protagonists. Unknown models are deliberately ineligible.
// Role recognition is only the first check. Also verify current behavior,
// location, availability and the provider’s independent adult checks on the actual actor.
constexpr Role classify(std::string_view name, unsigned category) {
    if (name == "s_f_x_pg_stripclubdancers_00" || name == "cs_bar_dancer" ||
        name == "cs_monalisa" || name == "s_f_y_aa_dancernine1nine_00" ||
        name == "s_f_y_aa_dancernine1ninecuban_00") return Role::Dancer;
    if (category == 7 && name.starts_with("s_f_")) return Role::Staff;
    if (category != 5 && category != 6) return Role::Unknown;
    if (!name.starts_with("a_m_") && !name.starts_with("a_f_")) return Role::Unknown;
    for (auto exclude : {"teen","kid","school","child","minor","baby","student","youth",
                         "promoter","worker","staff","security","cop_","dancer","_dj","bouncer"}) {
        if (name.find(exclude) != std::string_view::npos) return Role::Unknown;
    }
    if (name.starts_with("a_m_m_") || name.starts_with("a_f_m_") ||
        name.starts_with("a_m_o_") || name.starts_with("a_f_o_") ||
        name.find("nightlife") != std::string_view::npos) return Role::Guest;
    return Role::Unknown;
}

inline const vise_menu::ped_catalog::PedCatalogEntry* lookup(u64 model) {
    return vise_menu::ped_catalog::find_ped_catalog_entry(model);
}
inline Role role(u64 model) {
    // The club in the Scarlett campaign also streams these unnamed models.
    // Only the club-specific staff roles can use them, never a guest offer.
    if (model==0x08DF843E0D78A193ull) return Role::Staff;
    if (model==0x4280DAAFAEE27BD2ull) return Role::Dancer;
    auto item = lookup(model);
    return item ? classify(item->name,item->category_idx) : Role::Unknown;
}
}
