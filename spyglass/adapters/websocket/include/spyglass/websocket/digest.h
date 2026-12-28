#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace spyglass::websocket {

/// SHA-1 (RFC 3174), which the WebSocket handshake is defined with. Not for anything secret.
std::array<std::uint8_t, 20> sha1(std::string_view data);

/// The `Sec-WebSocket-Accept` value that answers `key` (RFC 6455 section 4.2.2).
std::string acceptFor(std::string_view key);

}  // namespace spyglass::websocket
