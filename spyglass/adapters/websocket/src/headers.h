#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>

/// The parts of HTTP that a WebSocket's opening handshake needs, for both of its ends.
namespace spyglass::websocket {

/// The other end's text, made safe for one line of the log.
std::string quoted(std::string_view s);

/// Header values by lower-case name.
using Headers = std::map<std::string, std::string, std::less<>>;

/// The header lines; nothing if one is malformed or repeated.
std::optional<Headers> parseHeaders(std::string_view lines);

/// The header `name`, in lower case; empty if there is none.
std::string_view valueOf(const Headers& headers, std::string_view name);

/// Whether a comma-separated header value lists `token`, in any case; `token` is in lower case.
bool lists(std::string_view value, std::string_view token);

}  // namespace spyglass::websocket
