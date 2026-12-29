#include "spyglass/websocket/connection.h"

#include <algorithm>
#include <map>
#include <optional>
#include <utility>

#include "spyglass/websocket/digest.h"

namespace spyglass::websocket {

namespace {

constexpr std::uint8_t kText = 0x1;
constexpr std::uint8_t kClose = 0x8;
constexpr std::uint8_t kPing = 0x9;
constexpr std::uint8_t kPong = 0xA;

constexpr std::uint16_t kProtocolError = 1002;
constexpr std::uint16_t kUnsupportedData = 1003;
constexpr std::uint16_t kTooBig = 1009;

// The longest part of a client's own text that goes in the log.
constexpr std::size_t kMaxQuoted = 100;

std::uint8_t byteAt(std::string_view s, std::size_t i) { return static_cast<std::uint8_t>(s[i]); }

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

// The client's text, made safe for one line of the log.
std::string quoted(std::string_view s) {
    std::string out = "\"";
    for (const char c : s.substr(0, kMaxQuoted)) out += c >= ' ' && c <= '~' ? c : '?';
    return out + "\"";
}

using Headers = std::map<std::string, std::string, std::less<>>;

// The header lines, by lower-case name; nothing if one is malformed or repeated.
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

// Whether a comma-separated header value lists `token`, in any case.
bool lists(std::string_view value, std::string_view token) {
    for (;;) {
        const auto comma = value.find(',');
        if (lower(trim(value.substr(0, comma))) == token) return true;
        if (comma == std::string_view::npos) return false;
        value = value.substr(comma + 1);
    }
}

}  // namespace

std::vector<std::string> Connection::received(std::string_view bytes) {
    std::vector<std::string> messages;
    if (state_ == State::Closed) return messages;
    input_.append(bytes);
    if (state_ == State::Handshake && !shakeHands()) return messages;
    while (state_ == State::Open && takeFrame(messages)) {
    }
    return messages;
}

void Connection::send(std::string_view text) {
    if (state_ == State::Open) sendFrame(kText, text);
}

std::string Connection::takeOutput() { return std::exchange(output_, {}); }

bool Connection::shakeHands() {
    const auto end = input_.find("\r\n\r\n");
    if (std::min(end, input_.size()) > kMaxHandshake) {
        refuse("431 Request Header Fields Too Large", "[WS-HANDSHAKE] the opening handshake is too long");
        return false;
    }
    if (end == std::string::npos) return false;
    const std::string request = input_.substr(0, end);
    input_.erase(0, end + 4);

    const auto lineEnd = request.find("\r\n");
    const std::string_view line = std::string_view(request).substr(0, lineEnd);
    const auto headers = parseHeaders(
        lineEnd == std::string::npos ? std::string_view{} : std::string_view(request).substr(lineEnd + 2));
    if (!line.starts_with("GET ") || !line.ends_with(" HTTP/1.1") || !headers) {
        refuse("400 Bad Request", "[WS-HANDSHAKE] not a WebSocket request: " + quoted(line));
        return false;
    }
    // Checked first: any web page can connect here, and learns nothing but that it is refused.
    const std::string_view origin = valueOf(*headers, "origin");
    if (std::ranges::find(origins_, origin) == origins_.end()) {
        refuse("403 Forbidden", "[WS-ORIGIN] refused a connection from " +
                                    (origin.empty() ? "a program without an origin" : quoted(origin)));
        return false;
    }
    const std::string_view key = valueOf(*headers, "sec-websocket-key");
    if (!lists(valueOf(*headers, "upgrade"), "websocket") ||
        !lists(valueOf(*headers, "connection"), "upgrade") || key.empty()) {
        refuse("400 Bad Request", "[WS-HANDSHAKE] the request doesn't ask for a WebSocket");
        return false;
    }
    if (valueOf(*headers, "sec-websocket-version") != "13") {
        refuse("426 Upgrade Required\r\nSec-WebSocket-Version: 13",
               "[WS-HANDSHAKE] the browser speaks another WebSocket version");
        return false;
    }
    output_ +=
        "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
        "Sec-WebSocket-Accept: " +
        acceptFor(key) + "\r\n\r\n";
    state_ = State::Open;
    return true;
}

void Connection::refuse(const char* status, std::string why) {
    output_ += std::string("HTTP/1.1 ") + status + "\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
    state_ = State::Closed;
    failure_ = std::move(why);
}

void Connection::fail(std::uint16_t code, std::string why) {
    sendFrame(kClose, std::string{static_cast<char>(code >> 8), static_cast<char>(code & 0xff)});
    state_ = State::Closed;
    failure_ = std::move(why);
}

bool Connection::takeFrame(std::vector<std::string>& messages) {
    if (input_.size() < 2) return false;
    const std::uint8_t first = byteAt(input_, 0);
    const std::uint8_t second = byteAt(input_, 1);
    const std::uint8_t opcode = first & 0x0f;
    // Extension bits, fragments and unmasked frames: the extension's browser sends none of these.
    if ((first & 0x70) != 0 || (first & 0x80) == 0 || (second & 0x80) == 0) {
        fail(kProtocolError, "[WS-FRAME] an extended, fragmented or unmasked frame");
        return false;
    }
    if (opcode != kText && opcode != kClose && opcode != kPing && opcode != kPong) {
        fail(kUnsupportedData, "[WS-FRAME] a frame of kind " + std::to_string(opcode) + ", not text");
        return false;
    }
    std::uint64_t length = second & 0x7f;
    if (opcode != kText && length > 125) {
        fail(kProtocolError, "[WS-FRAME] a control frame over 125 bytes");
        return false;
    }
    std::size_t header = 2;
    if (length >= 126) {
        const std::size_t extra = length == 126 ? 2 : 8;
        if (input_.size() < header + extra) return false;
        length = 0;
        for (std::size_t i = 0; i < extra; ++i) length = (length << 8) | byteAt(input_, header + i);
        header += extra;
    }
    if (length > kMaxMessage) {
        fail(kTooBig, "[WS-FRAME] a message of " + std::to_string(length) + " bytes");
        return false;
    }
    const auto size = static_cast<std::size_t>(length);
    if (input_.size() < header + 4 + size) return false;
    std::string payload = input_.substr(header + 4, size);
    for (std::size_t i = 0; i < size; ++i)
        payload[i] = static_cast<char>(byteAt(payload, i) ^ byteAt(input_, header + i % 4));
    input_.erase(0, header + 4 + size);

    if (opcode == kText) messages.push_back(std::move(payload));
    if (opcode == kPing) sendFrame(kPong, payload);
    if (opcode == kClose) {
        // Answered with the client's own code, as RFC 6455 section 5.5.1 suggests.
        sendFrame(kClose, std::string_view(payload).substr(0, 2));
        state_ = State::Closed;
    }
    return true;
}

void Connection::sendFrame(std::uint8_t opcode, std::string_view payload) {
    output_ += static_cast<char>(0x80 | opcode);
    if (payload.size() < 126) {
        output_ += static_cast<char>(payload.size());
    } else {
        const std::size_t extra = payload.size() <= 0xffff ? 2 : 8;
        output_ += static_cast<char>(extra == 2 ? 126 : 127);
        for (std::size_t i = extra; i-- > 0;)
            output_ += static_cast<char>((static_cast<std::uint64_t>(payload.size()) >> (8 * i)) & 0xff);
    }
    output_ += payload;
}

}  // namespace spyglass::websocket
