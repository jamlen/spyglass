// The connection to a program that serves a WebSocket (ADR 0023, ADR 0025), against one on loopback.
#include <doctest/doctest.h>

#include <functional>
#include <thread>

#include "spyglass/websocket/connection.h"
#include "spyglass/websocket/link.h"

using namespace spyglass;
using namespace std::chrono_literals;
using websocket::Link;

namespace {

// The program's end.
struct Server {
    tcp::Listener listener;
    std::optional<tcp::Stream> stream;
    websocket::Connection connection{{""}};
    std::vector<std::string> heard;

    explicit Server(std::uint16_t port = 0) { REQUIRE_FALSE(listener.open(port)); }

    void step() {
        if (!stream) {
            auto got = listener.accept();
            if (auto* s = std::get_if<tcp::Stream>(&got)) stream = std::move(*s);
        }
        if (!stream) return;
        const auto got = stream->read(4096);
        if (const auto* bytes = std::get_if<std::string>(&got)) {
            const auto messages = connection.received(*bytes);
            heard.insert(heard.end(), messages.begin(), messages.end());
        }
        if (const auto out = connection.takeOutput(); !out.empty()) stream->write(out);
    }
    bool open() const { return connection.state() == websocket::Connection::State::Open; }
};

bool soon(const std::function<bool()>& done) {
    for (int i = 0; i < 600; ++i) {
        if (done()) return true;
        std::this_thread::sleep_for(5ms);
    }
    return false;
}

}  // namespace

TEST_CASE("the link connects while wanted, hears messages, and says goodbye") {
    const auto now = Link::Clock::now();
    Server server;
    Link link(server.listener.port(), "/ws");
    link.poll(false, now);
    CHECK_FALSE(link.connected());
    REQUIRE(soon([&] {
        link.poll(true, now);
        server.step();
        return link.connected() == true && server.open();
    }));
    server.connection.send("hello");
    std::vector<std::string> heard;
    CHECK(soon([&] {
        server.step();
        heard = link.poll(true, now).messages;
        return !heard.empty();
    }));
    CHECK(heard == std::vector<std::string>{"hello"});
    // Sent just before the goodbye, as when Spyglass closes.
    link.send("last words");
    link.poll(false, now);
    CHECK_FALSE(link.connected());
    CHECK(soon([&] {
        server.step();
        return !server.open();
    }));
    CHECK(server.heard == std::vector<std::string>{"last words"});
}

TEST_CASE("the link tries again after five seconds, when the program starts late") {
    const auto now = Link::Clock::now();
    std::uint16_t port = 0;
    {
        Server gone;
        port = gone.listener.port();
    }
    Link link(port, "/ws");
    REQUIRE(soon([&] {
        link.poll(true, now);
        return link.connected() == false;
    }));
    Server server(port);
    link.poll(true, now + 4s);
    server.step();
    CHECK_FALSE(server.stream);
    CHECK(soon([&] {
        link.poll(true, now + 6s);
        server.step();
        return link.connected() == true;
    }));
}

TEST_CASE("the link says when the program closed, and gives up on one that never answers") {
    const auto now = Link::Clock::now();
    auto server = std::make_unique<Server>();
    Link link(server->listener.port(), "/ws");
    SUBCASE("closed") {
        REQUIRE(soon([&] {
            link.poll(true, now);
            server->step();
            return link.connected() == true;
        }));
        server.reset();
        CHECK(soon([&] {
            link.poll(true, now);
            return link.connected() == false;
        }));
    }
    SUBCASE("silent") {
        link.poll(true, now);
        CHECK_FALSE(link.connected());
        link.poll(true, now + 6s);
        CHECK(link.connected() == false);
    }
}
