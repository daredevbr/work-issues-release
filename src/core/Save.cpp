#include "Save.hpp"

#include "Wire.hpp"

namespace wi {
namespace {
using wire::append;
using wire::read;
bool valid(const Save& s) {
    if (s.messages > 3 || s.street.size() > maxPieces ||
        static_cast<unsigned>(s.language)>static_cast<unsigned>(Language::Portuguese)) return false;
    if (s.recovering() != !s.street.empty() || (s.recovering() && !s.invited())) return false;
    for (size_t i = 0; i < s.street.size(); ++i) {
        const Piece& p = s.street[i];
        if (!p.item() || !p.variant || !p.category) return false;
        for (size_t j=0; j<i; ++j) if (s.street[j].item() == p.item()) return false;
    }
    return true;
}
}

std::string encode(const Save& s) {
    if (!valid(s)) return {};
    std::string out("WI02");
    out.push_back(static_cast<char>(s.messages));
    out.push_back(static_cast<char>(s.street.size()));
    out.push_back(static_cast<char>(s.language));
    append(out, s.model);
    for (const auto& p: s.street) {
        append(out, p.key);
        append(out, p.variant);
        append(out, p.category);
    }
    return out;
}
std::optional<Save> decode(std::string_view bytes) {
    const bool legacy=bytes.starts_with("WI01");
    if (bytes.size() < (legacy?14u:15u) || (!legacy && !bytes.starts_with("WI02"))) return {};
    bytes.remove_prefix(4);
    Save s;
    s.messages = static_cast<std::uint8_t>(bytes[0]);
    const auto count = static_cast<unsigned char>(bytes[1]);
    bytes.remove_prefix(2);
    if (!legacy) {
        s.language=static_cast<Language>(static_cast<unsigned char>(bytes.front()));
        bytes.remove_prefix(1);
    }
    if (count > maxPieces || bytes.size() != 8u + 16u * count) return {};
    s.model = read<u64>(bytes);
    for (unsigned i=0; i<count; ++i)
        s.street.push_back({read<u64>(bytes), read<u32>(bytes), read<u32>(bytes)});
    if (!valid(s)) return {};
    return s;
}
}
