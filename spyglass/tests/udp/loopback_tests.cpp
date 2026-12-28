#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include "spyglass/udp/loopback.h"

using namespace spyglass::udp;

namespace {

// A datagram on loopback can take a moment to arrive.
Received next(Loopback& socket, std::size_t maxBytes) {
    for (int i = 0; i < 200; ++i) {
        auto received = socket.receive(maxBytes);
        if (!std::holds_alternative<Empty>(received)) return received;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return Empty{};
}

}  // namespace

TEST_CASE("a datagram arrives with the port to answer") {
    Loopback a, b;
    REQUIRE_FALSE(a.open(0));
    REQUIRE_FALSE(b.open(0));
    REQUIRE_FALSE(a.send("hello", Peer{b.port()}));
    const auto received = next(b, 100);
    REQUIRE(std::holds_alternative<Datagram>(received));
    CHECK(std::get<Datagram>(received).text == "hello");
    CHECK(std::get<Datagram>(received).from.port == a.port());
    CHECK(std::holds_alternative<Empty>(b.receive(100)));
}

TEST_CASE("a datagram over the size is dropped and the next still arrives") {
    Loopback a, b;
    REQUIRE_FALSE(a.open(0));
    REQUIRE_FALSE(b.open(0));
    REQUIRE_FALSE(a.send("12345", Peer{b.port()}));
    REQUIRE_FALSE(a.send("1234", Peer{b.port()}));
    CHECK(std::holds_alternative<TooLarge>(next(b, 4)));
    const auto received = next(b, 4);
    REQUIRE(std::holds_alternative<Datagram>(received));
    CHECK(std::get<Datagram>(received).text == "1234");
}

TEST_CASE("a port in use can't be opened, and can once it is closed") {
    Loopback a, b;
    REQUIRE_FALSE(a.open(0));
    const auto port = a.port();
    CHECK(b.open(port).has_value());
    CHECK(b.port() == 0);
    a.close();
    CHECK_FALSE(b.open(port).has_value());
}

TEST_CASE("sending where nothing listens doesn't stop later datagrams") {
    Loopback a, b, gone;
    REQUIRE_FALSE(a.open(0));
    REQUIRE_FALSE(b.open(0));
    REQUIRE_FALSE(gone.open(0));
    const Peer nobody{gone.port()};
    gone.close();
    REQUIRE_FALSE(a.send("lost", nobody));
    REQUIRE_FALSE(b.send("kept", Peer{a.port()}));
    CHECK(std::holds_alternative<Datagram>(next(a, 100)));
}
