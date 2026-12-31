#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace spyglass::websocket {

/// `bytes` in base64 (RFC 4648 section 4).
std::string base64(std::span<const std::uint8_t> bytes);

/// SHA-1 (RFC 3174), which the WebSocket handshake is defined with. Not for anything secret.
std::array<std::uint8_t, 20> sha1(std::string_view data);

/// The `Sec-WebSocket-Accept` value that answers `key` (RFC 6455 section 4.2.2).
std::string acceptFor(std::string_view key);

}  // namespace spyglass::websocket
