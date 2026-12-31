#include "spyglass/websocket/connection.h"

#include <algorithm>
#include <utility>
#include <variant>

#include "frames.h"
#include "headers.h"
#include "spyglass/websocket/digest.h"

namespace spyglass::websocket {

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
    if (state_ == State::Open) appendFrame(output_, kText, text);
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
    appendFrame(output_, kClose, closePayload(code));
    state_ = State::Closed;
    failure_ = std::move(why);
}

bool Connection::takeFrame(std::vector<std::string>& messages) {
    auto taken = websocket::takeFrame(input_, From::Client);
    if (auto* bad = std::get_if<BadFrame>(&taken)) {
        fail(bad->code, std::move(bad->why));
        return false;
    }
    auto* frame = std::get_if<Frame>(&taken);
    if (!frame) return false;
    if (frame->opcode == kText) messages.push_back(std::move(frame->payload));
    if (frame->opcode == kPing) appendFrame(output_, kPong, frame->payload);
    if (frame->opcode == kClose) {
        // Answered with the client's own code, as RFC 6455 section 5.5.1 suggests.
        appendFrame(output_, kClose, std::string_view(frame->payload).substr(0, 2));
        state_ = State::Closed;
    }
    return true;
}

}  // namespace spyglass::websocket
