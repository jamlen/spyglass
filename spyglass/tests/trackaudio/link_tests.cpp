// The connection to TrackAudio (ADR 0023), against a WebSocket on loopback in its place.
#include <doctest/doctest.h>

#include <functional>
#include <thread>

#include "spyglass/trackaudio/link.h"
#include "spyglass/websocket/connection.h"

using namespace spyglass;
using namespace std::chrono_literals;
using trackaudio::Link;

namespace {

// TrackAudio's end.
struct Server {
    tcp::Listener listener;
    std::optional<tcp::Stream> stream;
    websocket::Connection connection{{""}};

    explicit Server(std::uint16_t port = 0) { REQUIRE_FALSE(listener.open(port)); }

    void step() {
        if (!stream) {
            auto got = listener.accept();
            if (auto* s = std::get_if<tcp::Stream>(&got)) stream = std::move(*s);
        }
        if (!stream) return;
        const auto got = stream->read(4096);
        if (const auto* bytes = std::get_if<std::string>(&got)) connection.received(*bytes);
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
    Link link(server.listener.port());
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
    link.poll(false, now);
    CHECK_FALSE(link.connected());
    CHECK(soon([&] {
        server.step();
        return !server.open();
    }));
}

TEST_CASE("the link tries again after five seconds, when TrackAudio starts late") {
    const auto now = Link::Clock::now();
    std::uint16_t port = 0;
    {
        Server gone;
        port = gone.listener.port();
    }
    Link link(port);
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

TEST_CASE("the link says when TrackAudio closed, and gives up on one that never answers") {
    const auto now = Link::Clock::now();
    auto server = std::make_unique<Server>();
    Link link(server->listener.port());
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
