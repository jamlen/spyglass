#include "spyglass/websocket/client.h"

#include <algorithm>
#include <array>
#include <utility>
#include <variant>

#include "frames.h"
#include "headers.h"
#include "spyglass/websocket/digest.h"

namespace spyglass::websocket {

namespace {

constexpr std::uint16_t kNormalClose = 1000;
constexpr std::uint16_t kProtocolError = 1002;

std::string newKey(const Client::Random& random) {
    std::array<std::uint8_t, 16> bytes{};
    for (std::size_t i = 0; i < bytes.size(); i += 4) {
        const std::uint32_t part = random();
        for (std::size_t k = 0; k < 4; ++k) bytes[i + k] = static_cast<std::uint8_t>(part >> (8 * k));
    }
    return base64(bytes);
}

}  // namespace

Client::Client(const std::string& host, const std::string& path, Random random)
    : random_(std::move(random)), key_(newKey(random_)) {
    output_ = "GET " + path + " HTTP/1.1\r\nHost: " + host +
              "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
              "Sec-WebSocket-Key: " +
              key_ + "\r\n\r\n";
}

std::vector<std::string> Client::received(std::string_view bytes) {
    std::vector<std::string> messages;
    if (state_ == State::Closed) return messages;
    input_.append(bytes);
    if (state_ == State::Handshake && !shakeHands()) return messages;
    while (state_ == State::Open && takeFrame(messages)) {
    }
    return messages;
}

void Client::send(std::string_view text) {
    if (state_ == State::Open) appendFrame(output_, kText, text, random_());
}

void Client::close() {
    if (state_ == State::Open) appendFrame(output_, kClose, closePayload(kNormalClose), random_());
    state_ = State::Closed;
}

std::string Client::takeOutput() { return std::exchange(output_, {}); }

bool Client::shakeHands() {
    const auto end = input_.find("\r\n\r\n");
    if (std::min(end, input_.size()) > kMaxHandshake) {
        fail("[WS-ANSWER] the answer to the opening handshake is too long");
        return false;
    }
    if (end == std::string::npos) return false;
    const std::string answer = input_.substr(0, end);
    input_.erase(0, end + 4);

    const auto lineEnd = answer.find("\r\n");
    const std::string_view line = std::string_view(answer).substr(0, lineEnd);
    const auto headers = parseHeaders(
        lineEnd == std::string::npos ? std::string_view{} : std::string_view(answer).substr(lineEnd + 2));
    if (!line.starts_with("HTTP/1.1 101") || !headers || !lists(valueOf(*headers, "upgrade"), "websocket") ||
        !lists(valueOf(*headers, "connection"), "upgrade") ||
        valueOf(*headers, "sec-websocket-accept") != acceptFor(key_)) {
        fail("[WS-ANSWER] it didn't agree to a WebSocket: " + quoted(line));
        return false;
    }
    state_ = State::Open;
    return true;
}

void Client::fail(std::string why) {
    state_ = State::Closed;
    failure_ = std::move(why);
}

bool Client::takeFrame(std::vector<std::string>& messages) {
    auto taken = websocket::takeFrame(input_, From::Server);
    if (auto* bad = std::get_if<BadFrame>(&taken)) {
        appendFrame(output_, kClose, closePayload(bad->code), random_());
        fail(std::move(bad->why));
        return false;
    }
    auto* frame = std::get_if<Frame>(&taken);
    if (!frame) return false;
    if (frame->opcode == kText || frame->opcode == kContinued) {
        const bool more = frame->opcode == kContinued;
        if (more != parts_.has_value() ||
            (parts_ && parts_->size() + frame->payload.size() > kMaxServerMessage)) {
            appendFrame(output_, kClose, closePayload(kProtocolError), random_());
            fail("[WS-PARTS] a message's parts out of order, or too long together");
            return false;
        }
        if (!parts_) parts_.emplace();
        *parts_ += frame->payload;
        if (frame->last) messages.push_back(*std::exchange(parts_, std::nullopt));
    }
    if (frame->opcode == kPing) appendFrame(output_, kPong, frame->payload, random_());
    if (frame->opcode == kClose) {
        appendFrame(output_, kClose, std::string_view(frame->payload).substr(0, 2), random_());
        state_ = State::Closed;
    }
    return true;
}

}  // namespace spyglass::websocket
