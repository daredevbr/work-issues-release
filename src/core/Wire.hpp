#pragma once

#include <string>
#include <string_view>
#include <type_traits>

namespace wi::wire {
// Explicit little-endian fields only. Decoders verify the record length
// before reading. No compiler padding, pointers or live game references.
template<class T> void append(std::string& out,T value) {
    static_assert(std::is_unsigned_v<T>);
    for (size_t i=0;i<sizeof(T);++i)
        out.push_back(static_cast<char>((value >> (i*8)) & 255));
}
template<class T> T read(std::string_view& in) {
    static_assert(std::is_unsigned_v<T>);
    T value{};
    for (size_t i=0;i<sizeof(T);++i)
        value|=static_cast<T>(static_cast<unsigned char>(in[i])) << (i*8);
    in.remove_prefix(sizeof(T));
    return value;
}
}
