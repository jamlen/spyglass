#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace spyglass::rig {

/// `text` in upper case as an ICAO airport or aircraft type code: 2 to 4 ASCII letters and digits.
/// Nothing for anything else, as a pilot may file anything.
inline std::optional<std::string> icaoCode(std::string_view text) {
    if (text.size() < 2 || text.size() > 4) return std::nullopt;
    std::string code;
    for (const char c : text) {
        if (c >= 'a' && c <= 'z')
            code += static_cast<char>(c - 'a' + 'A');
        else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            code += c;
        else
            return std::nullopt;
    }
    return code;
}

}  // namespace spyglass::rig
