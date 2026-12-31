#include "frames.h"

#include <array>
#include <cstddef>

#include "spyglass/websocket/client.h"

namespace spyglass::websocket {

namespace {

constexpr std::uint16_t kProtocolError = 1002;
constexpr std::uint16_t kUnsupportedData = 1003;
constexpr std::uint16_t kTooBig = 1009;

std::uint8_t byteAt(std::string_view s, std::size_t i) { return static_cast<std::uint8_t>(s[i]); }

}  // namespace

std::variant<Partial, Frame, BadFrame> takeFrame(std::string& input, From from) {
    if (input.size() < 2) return Partial{};
    const std::uint8_t first = byteAt(input, 0);
    const std::uint8_t second = byteAt(input, 1);
    const std::uint8_t opcode = first & 0x0f;
    const bool masked = (second & 0x80) != 0;
    const bool last = (first & 0x80) != 0;
    // The browser sends no fragments. Neither end sends extension bits or the wrong masking.
    const bool mayGoOn = from == From::Server && (opcode == kText || opcode == kContinued);
    if ((first & 0x70) != 0 || (!last && !mayGoOn) || masked != (from == From::Client))
        return BadFrame{kProtocolError, std::string("[WS-FRAME] an extended, fragmented or ") +
                                            (from == From::Client ? "unmasked" : "masked") + " frame"};
    if (opcode != kText && !(opcode == kContinued && from == From::Server) && opcode != kClose &&
        opcode != kPing && opcode != kPong)
        return BadFrame{kUnsupportedData,
                        "[WS-FRAME] a frame of kind " + std::to_string(opcode) + ", not text"};
    std::uint64_t length = second & 0x7f;
    if (opcode >= kClose && length > 125)
        return BadFrame{kProtocolError, "[WS-FRAME] a control frame over 125 bytes"};
    std::size_t header = 2;
    if (length >= 126) {
        const std::size_t extra = length == 126 ? 2 : 8;
        if (input.size() < header + extra) return Partial{};
        length = 0;
        for (std::size_t i = 0; i < extra; ++i) length = (length << 8) | byteAt(input, header + i);
        header += extra;
    }
    if (length > (from == From::Client ? kMaxMessage : kMaxServerMessage))
        return BadFrame{kTooBig, "[WS-FRAME] a message of " + std::to_string(length) + " bytes"};
    const auto size = static_cast<std::size_t>(length);
    const std::size_t mask = header;
    if (masked) header += 4;
    if (input.size() < header + size) return Partial{};
    std::string payload = input.substr(header, size);
    if (masked)
        for (std::size_t i = 0; i < size; ++i)
            payload[i] = static_cast<char>(byteAt(payload, i) ^ byteAt(input, mask + i % 4));
    input.erase(0, header + size);
    return Frame{opcode, std::move(payload), last};
}

void appendFrame(std::string& output, std::uint8_t opcode, std::string_view payload,
                 std::optional<std::uint32_t> mask) {
    const int maskBit = mask ? 0x80 : 0;
    output += static_cast<char>(0x80 | opcode);
    if (payload.size() < 126) {
        output += static_cast<char>(maskBit | static_cast<int>(payload.size()));
    } else {
        const std::size_t extra = payload.size() <= 0xffff ? 2 : 8;
        output += static_cast<char>(maskBit | (extra == 2 ? 126 : 127));
        for (std::size_t i = extra; i-- > 0;)
            output += static_cast<char>((static_cast<std::uint64_t>(payload.size()) >> (8 * i)) & 0xff);
    }
    if (!mask) {
        output += payload;
        return;
    }
    std::array<char, 4> key{};
    for (std::size_t i = 0; i < key.size(); ++i) key[i] = static_cast<char>((*mask >> (24 - 8 * i)) & 0xff);
    output.append(key.data(), key.size());
    for (std::size_t i = 0; i < payload.size(); ++i) output += static_cast<char>(payload[i] ^ key[i % 4]);
}

std::string closePayload(std::uint16_t code) {
    return {static_cast<char>(code >> 8), static_cast<char>(code & 0xff)};
}

}  // namespace spyglass::websocket
