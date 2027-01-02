// The client's end of a WebSocket (ADR 0023), against RFC 6455's examples and our own server's end.
#include <doctest/doctest.h>

#include "spyglass/websocket/client.h"

using namespace spyglass;
using websocket::Client;
using websocket::Connection;
using Messages = std::vector<std::string>;

namespace {

Client client() {
    return {"127.0.0.1:49080", "/ws", [] { return 0x37fa213du; }};
}

// A client and the server it shook hands with. A client that isn't a browser sends no origin.
struct Pair {
    Client client = ::client();
    Connection server{{""}};

    Pair() {
        server.received(client.takeOutput());
        client.received(server.takeOutput());
    }
};

}  // namespace

TEST_CASE("the client asks for a WebSocket at its path") {
    const auto request = client().takeOutput();
    CHECK(request.starts_with("GET /ws HTTP/1.1\r\nHost: 127.0.0.1:49080\r\n"));
    CHECK(request.ends_with("\r\n\r\n"));
}

TEST_CASE("a client and a server shake hands, and the server's messages arrive") {
    Pair p;
    CHECK(p.client.state() == Client::State::Open);
    p.server.send("one");
    p.server.send(std::string(300, 'x'));
    CHECK(p.client.received(p.server.takeOutput()) == Messages{"one", std::string(300, 'x')});
}

TEST_CASE("a message sent with the handshake's answer isn't lost, nor one that comes in parts") {
    Client c = client();
    Connection server({""});
    server.received(c.takeOutput());
    server.send("first");
    const auto bytes = server.takeOutput();
    Messages got;
    for (const char byte : bytes)
        for (auto& m : c.received(std::string_view(&byte, 1))) got.push_back(std::move(m));
    CHECK(got == Messages{"first"});
}

TEST_CASE("a ping is answered with a masked pong") {
    Pair p;
    p.client.received(std::string("\x89\x05Hello", 7));
    // RFC 6455 section 5.7's masked pong, with the same mask.
    CHECK(p.client.takeOutput() == std::string("\x8a\x85\x37\xfa\x21\x3d\x7f\x9f\x4d\x51\x58", 11));
}

TEST_CASE("either end can close") {
    Pair p;
    SUBCASE("the client") {
        p.client.close();
        p.server.received(p.client.takeOutput());
        CHECK(p.server.state() == Connection::State::Closed);
        CHECK(p.server.failure() == "");
    }
    SUBCASE("the server") {
        p.client.received(std::string("\x88\x02\x03\xe8", 4));
        CHECK(p.client.state() == Client::State::Closed);
        CHECK(p.client.failure() == "");
    }
}

TEST_CASE("an answer that isn't a WebSocket's is refused") {
    for (const char* answer :
         {"HTTP/1.1 200 OK\r\n\r\n",
          "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
          "Sec-WebSocket-Accept: bm90IHRoZSByaWdodCBvbmU=\r\n\r\n"}) {
        Client c = client();
        c.received(answer);
        CHECK(c.state() == Client::State::Closed);
        CHECK(c.failure().starts_with("[WS-ANSWER]"));
    }
}

TEST_CASE("a masked frame from the server closes the connection") {
    Pair p;
    p.client.received(std::string("\x81\x85\x37\xfa\x21\x3d\x7f\x9f\x4d\x51\x58", 11));
    CHECK(p.client.state() == Client::State::Closed);
    CHECK(p.client.failure().starts_with("[WS-FRAME]"));
}

TEST_CASE("the client's messages arrive at the server") {
    Pair p;
    p.client.send("one");
    CHECK(p.server.received(p.client.takeOutput()) == Messages{"one"});
}

TEST_CASE("a message in several frames arrives as one, around a ping") {
    Pair p;
    CHECK(p.client.received(std::string("\x01\x03one\x89\x00\x00\x01,", 10)).empty());
    CHECK(p.client.received(std::string("\x80\x03two", 5)) == Messages{"one,two"});
}

TEST_CASE("parts out of order close the connection") {
    Pair p;
    SUBCASE("more of nothing") { p.client.received(std::string("\x80\x03two", 5)); }
    SUBCASE("a new message in the middle of one") {
        p.client.received(std::string("\x01\x03one\x81\x03two", 10));
    }
    CHECK(p.client.state() == Client::State::Closed);
    CHECK(p.client.failure().starts_with("[WS-PARTS]"));
}

TEST_CASE("the client takes longer messages than the server does") {
    Pair p;
    const std::string body(200000, 'x');
    CHECK(p.client.received(std::string("\x81\x7f\x00\x00\x00\x00\x00\x03\x0d\x40", 10) + body) ==
          Messages{body});
}
