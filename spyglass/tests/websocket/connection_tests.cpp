// The browser link's WebSocket core (ADR 0014 rule 8), against the examples in RFC 6455.
#include <doctest/doctest.h>

#include "spyglass/websocket/connection.h"
#include "spyglass/websocket/digest.h"

using namespace spyglass;
using websocket::Connection;
using Messages = std::vector<std::string>;

namespace {

const std::string kOrigin = "chrome-extension://abcdefghijklmnopabcdefghijklmnop";
const std::string kOtherOrigin = "chrome-extension://ponmlkjihgfedcbaponmlkjihgfedcba";

std::string handshake(const std::string& origin = "Origin: " + kOrigin + "\r\n",
                      const std::string& version = "13") {
    return "GET / HTTP/1.1\r\nHost: 127.0.0.1:52701\r\nConnection: keep-alive, Upgrade\r\n"
           "Upgrade: websocket\r\n" +
           origin + "Sec-WebSocket-Version: " + version +
           "\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
           "Sec-WebSocket-Extensions: permessage-deflate\r\n\r\n";
}

// A client's frame, masked as RFC 6455 section 5.7's examples are.
std::string frame(std::uint8_t first, const std::string& payload) {
    const std::string mask = "\x37\xfa\x21\x3d";
    std::string out(1, static_cast<char>(first));
    if (payload.size() < 126) {
        out += static_cast<char>(0x80 | payload.size());
    } else {
        out += static_cast<char>(0x80 | 127);
        for (int shift = 56; shift >= 0; shift -= 8)
            out += static_cast<char>((static_cast<std::uint64_t>(payload.size()) >> shift) & 0xff);
    }
    out += mask;
    for (std::size_t i = 0; i < payload.size(); ++i) out += static_cast<char>(payload[i] ^ mask[i % 4]);
    return out;
}

std::string text(const std::string& payload) { return frame(0x81, payload); }

Connection open() {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake());
    c.takeOutput();
    return c;
}

}  // namespace

TEST_CASE("SHA-1 of RFC 3174's example") {
    const auto digest = websocket::sha1("abc");
    CHECK((digest[0] == 0xA9 && digest[1] == 0x99 && digest[19] == 0x9D));
}

TEST_CASE("SHA-1 of a message that needs a second block") {
    const auto digest = websocket::sha1("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    CHECK((digest[0] == 0x84 && digest[1] == 0x98 && digest[19] == 0xF1));
}

TEST_CASE("the accept value is RFC 6455's for its example key") {
    CHECK(websocket::acceptFor("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
}

TEST_CASE("the extension's handshake is accepted") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake());
    CHECK(c.takeOutput() ==
          "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
          "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n");
}

TEST_CASE("a handshake that arrives in pieces is accepted") {
    Connection c({kOrigin, kOtherOrigin});
    for (const char byte : handshake()) c.received(std::string_view(&byte, 1));
    CHECK(c.state() == Connection::State::Open);
}

TEST_CASE("a web page's handshake is refused") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake("Origin: https://example.com\r\n"));
    CHECK(c.takeOutput().starts_with("HTTP/1.1 403 Forbidden\r\n"));
}

TEST_CASE("a refused web page is named for the log") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake("Origin: https://example.com\r\n"));
    CHECK(c.failure() == "[WS-ORIGIN] refused a connection from \"https://example.com\"");
}

TEST_CASE("a handshake without an origin is refused") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake(""));
    CHECK(c.failure() == "[WS-ORIGIN] refused a connection from a program without an origin");
}

TEST_CASE("a handshake with two origins is refused") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake("Origin: https://example.com\r\nOrigin: " + kOrigin + "\r\n"));
    CHECK(c.state() == Connection::State::Closed);
}

TEST_CASE("the extension's other origin is accepted") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake("Origin: " + kOtherOrigin + "\r\n"));
    CHECK(c.state() == Connection::State::Open);
}

TEST_CASE("an origin that only starts with the extension's is refused") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake("Origin: " + kOrigin + ".example.com\r\n"));
    CHECK(c.state() == Connection::State::Closed);
}

TEST_CASE("another WebSocket version is refused") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(handshake("Origin: " + kOrigin + "\r\n", "8"));
    CHECK(c.takeOutput().starts_with("HTTP/1.1 426 "));
}

TEST_CASE("something that isn't HTTP is refused") {
    Connection c({kOrigin, kOtherOrigin});
    c.received("hello\r\n\r\n");
    CHECK(c.takeOutput().starts_with("HTTP/1.1 400 "));
}

TEST_CASE("an endless handshake is refused") {
    Connection c({kOrigin, kOtherOrigin});
    c.received(std::string(websocket::kMaxHandshake + 1, 'a'));
    CHECK(c.takeOutput().starts_with("HTTP/1.1 431 "));
}

TEST_CASE("a message sent with the handshake is received") {
    Connection c({kOrigin, kOtherOrigin});
    CHECK(c.received(handshake() + text("Hello")) == Messages{"Hello"});
}

TEST_CASE("RFC 6455's masked text frame is received") {
    Connection c = open();
    CHECK(c.received("\x81\x85\x37\xfa\x21\x3d\x7f\x9f\x4d\x51\x58") == Messages{"Hello"});
}

TEST_CASE("two messages in one read are both received") {
    Connection c = open();
    CHECK(c.received(text("one") + text("two")) == Messages{"one", "two"});
}

TEST_CASE("a message split across reads is received once whole") {
    Connection c = open();
    const std::string whole = text("Hello");
    c.received(whole.substr(0, 7));
    CHECK(c.received(whole.substr(7)) == Messages{"Hello"});
}

TEST_CASE("the largest message is received") {
    Connection c = open();
    const std::string big(websocket::kMaxMessage, 'x');
    CHECK(c.received(text(big)) == Messages{big});
}

TEST_CASE("a larger message closes the connection") {
    Connection c = open();
    c.received(text(std::string(websocket::kMaxMessage + 1, 'x')));
    CHECK(c.takeOutput() == std::string("\x88\x02\x03\xf1"));
}

TEST_CASE("a binary frame closes the connection") {
    Connection c = open();
    c.received(frame(0x82, "x"));
    CHECK(c.takeOutput() == std::string("\x88\x02\x03\xeb"));
}

TEST_CASE("a fragmented message closes the connection") {
    Connection c = open();
    c.received(frame(0x01, "Hel"));
    CHECK(c.state() == Connection::State::Closed);
}

TEST_CASE("a compressed frame closes the connection") {
    Connection c = open();
    c.received(frame(0xC1, "x"));
    CHECK(c.state() == Connection::State::Closed);
}

TEST_CASE("an unmasked frame closes the connection") {
    Connection c = open();
    c.received("\x81\x05Hello");
    CHECK(c.state() == Connection::State::Closed);
}

TEST_CASE("nothing is received after the connection closed") {
    Connection c = open();
    CHECK(c.received(frame(0x88, "") + text("late")) == Messages{});
}

TEST_CASE("a ping is answered with its payload") {
    Connection c = open();
    c.received(frame(0x89, "Hello"));
    CHECK(c.takeOutput() == "\x8a\x05Hello");
}

TEST_CASE("a close is answered with its code") {
    Connection c = open();
    c.received(frame(0x88, "\x03\xe8 bye"));
    CHECK(c.takeOutput() == "\x88\x02\x03\xe8");
}

TEST_CASE("a normal close isn't a failure") {
    Connection c = open();
    c.received(frame(0x88, "\x03\xe8"));
    CHECK(c.failure().empty());
}

TEST_CASE("a message is sent as RFC 6455's unmasked text frame") {
    Connection c = open();
    c.send("Hello");
    CHECK(c.takeOutput() == "\x81\x05Hello");
}

TEST_CASE("a message over 125 bytes is sent with a two-byte length") {
    Connection c = open();
    c.send(std::string(256, 'x'));
    CHECK(c.takeOutput().substr(0, 4) == std::string("\x81\x7e\x01\x00", 4));
}

TEST_CASE("nothing is sent before the handshake") {
    Connection c({kOrigin, kOtherOrigin});
    c.send("Hello");
    CHECK(c.takeOutput().empty());
}
