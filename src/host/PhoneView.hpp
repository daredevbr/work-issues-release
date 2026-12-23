#pragma once

#include "core/Config.hpp"
#include "core/Handset.hpp"
#include "host/Journal.hpp"
#include <string>
#include <vector>

namespace wi::host {
// The locale files also accept older custom strings up to 255 bytes. The
// provider has narrower limits on some labels. Keep the saved text intact.
std::string phoneLabel(std::string_view text,size_t maxBytes);

// Owning value types keep all UTF-8 data alive through the synchronous C call.
// No VISE page, input hook, home token or phone drawing is owned by WI.
struct PhonePage {
    struct Choice {
        u32 id, flags;
        std::string label, detail;
        bool operator==(const Choice&) const = default;
    };
    struct Bubble {
        bool outgoing;
        std::string text;
        bool operator==(const Bubble&) const = default;
    };
    std::string title, subtitle, body, hint;
    std::vector<Choice> choices;
    std::vector<Bubble> messages;
    u32 selected{};
    bool operator==(const PhonePage&) const = default;
};

struct PhoneView {
    const Handset& nav;
    const Text& text;
    const Settings& cfg;
    const Save& save;
    const Journal& journal;
    PhonePage compose() const;
private:
    struct Row { std::string label,value; };
    std::string language() const;
    std::string title() const;
    std::string primary() const;
    std::string status(size_t index) const;
    std::string historyStatus() const;
    std::string optionLabel(size_t index) const;
    std::string optionHint() const;
    bool optionAvailable(size_t index) const;
    std::string optionValue(size_t index) const;
    std::string cash(u64 dollars) const;
    std::vector<Row> rows() const;
};
}
