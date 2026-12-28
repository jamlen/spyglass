#include "spyglass/rig/callsign.h"

namespace spyglass::rig {

namespace {

bool isAsciiAlnum(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

char toAsciiUpper(char c) { return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c; }

}  // namespace

std::optional<Callsign> Callsign::parse(std::string_view raw) {
    std::string value;
    for (char c : raw) {
        if (c == ' ' || c == '-') continue;
        if (!isAsciiAlnum(c)) return std::nullopt;
        value.push_back(toAsciiUpper(c));
    }
    if (value.empty()) return std::nullopt;
    return Callsign(std::move(value));
}

}  // namespace spyglass::rig
