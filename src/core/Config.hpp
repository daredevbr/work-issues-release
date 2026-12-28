#pragma once

#include "Types.hpp"

#include <filesystem>
#include <map>
#include <string>

namespace wi {
using Strings = std::map<std::string, std::string, std::less<>>;
Strings readKeys(const std::filesystem::path& path);
Settings loadSettings(const std::filesystem::path& file);

class Text {
    Strings en_, pt_;
    bool portuguese_{};
public:
    explicit Text(const std::filesystem::path& folder);
    void select(Language preference, u32 languageTag) {
        portuguese_ = preference == Language::Portuguese || (preference == Language::Auto &&
                      (languageTag == 0xBCC4F740 || languageTag == 0x6FCDF60B));
    }
    const std::string& operator()(std::string_view key) const;
    bool portuguese() const { return portuguese_; }
    std::string amount(std::string_view key, Money value) const;
    std::string exhausted(u64 availableAt) const;
    std::string line(std::string_view key, u32 index) const;
};
}
