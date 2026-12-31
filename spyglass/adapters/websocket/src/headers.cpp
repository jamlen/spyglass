#include "headers.h"

#include <algorithm>

namespace spyglass::websocket {

namespace {

// The longest part of the other end's own text that goes in the log.
constexpr std::size_t kMaxQuoted = 100;

std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return out;
}

std::string_view trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string_view::npos) return {};
    return s.substr(first, s.find_last_not_of(" \t") - first + 1);
}

}  // namespace

std::string quoted(std::string_view s) {
    std::string out = "\"";
    for (const char c : s.substr(0, kMaxQuoted)) out += c >= ' ' && c <= '~' ? c : '?';
    return out + "\"";
}

std::optional<Headers> parseHeaders(std::string_view lines) {
    Headers headers;
    while (!lines.empty()) {
        const auto end = lines.find("\r\n");
        const std::string_view line = lines.substr(0, end);
        lines = end == std::string_view::npos ? std::string_view{} : lines.substr(end + 2);
        const auto colon = line.find(':');
        if (colon == std::string_view::npos || colon == 0) return std::nullopt;
        if (!headers.emplace(lower(line.substr(0, colon)), trim(line.substr(colon + 1))).second)
            return std::nullopt;
    }
    return headers;
}

std::string_view valueOf(const Headers& headers, std::string_view name) {
    const auto it = headers.find(name);
    return it == headers.end() ? std::string_view{} : std::string_view(it->second);
}

bool lists(std::string_view value, std::string_view token) {
    for (;;) {
        const auto comma = value.find(',');
        if (lower(trim(value.substr(0, comma))) == token) return true;
        if (comma == std::string_view::npos) return false;
        value = value.substr(comma + 1);
    }
}

}  // namespace spyglass::websocket
