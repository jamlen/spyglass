#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

/// WebSocket frames (RFC 6455 section 5), for both ends of a connection.
namespace spyglass::websocket {

inline constexpr std::uint8_t kContinued = 0x0;
inline constexpr std::uint8_t kText = 0x1;
inline constexpr std::uint8_t kClose = 0x8;
inline constexpr std::uint8_t kPing = 0x9;
inline constexpr std::uint8_t kPong = 0xA;

/// Not all of the next frame has arrived.
struct Partial {};
/// One whole frame, unmasked: text, more of a text, close, ping or pong.
struct Frame {
    std::uint8_t opcode = 0;
    std::string payload;
    /// It ends its message. Only a server's text may go on in further frames.
    bool last = true;
};
/// A frame neither end of Spyglass's links sends.
struct BadFrame {
    /// The close code to answer with (RFC 6455 section 7.4.1).
    std::uint16_t code = 0;
    /// Why, for the log, starting with an error id.
    std::string why;
};

/// Who sent a frame: a client masks its frames, and a server doesn't.
enum class From { Client, Server };

/// Takes the next frame off the front of `input`.
std::variant<Partial, Frame, BadFrame> takeFrame(std::string& input, From from);

/// Adds a frame to `output`, masked with `mask` if there is one.
void appendFrame(std::string& output, std::uint8_t opcode, std::string_view payload,
                 std::optional<std::uint32_t> mask = std::nullopt);

/// The payload of a close frame with `code`.
std::string closePayload(std::uint16_t code);

}  // namespace spyglass::websocket
