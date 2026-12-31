#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include "spyglass/tcp/connector.h"

using namespace spyglass;
using namespace spyglass::tcp;

namespace {

// Tries `step` until it isn't Empty: loopback can take a moment.
template <class Step>
auto soon(Step step) {
    auto got = step();
    for (int i = 0; i < 600 && std::holds_alternative<Empty>(got); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        got = step();
    }
    return got;
}

}  // namespace

TEST_CASE("a connector reaches a listener, and both ends can talk") {
    Listener listener;
    REQUIRE_FALSE(listener.open(0));
    Connector connector;
    REQUIRE_FALSE(connector.start(listener.port()));
    auto made = soon([&] { return connector.poll(); });
    REQUIRE(std::holds_alternative<Stream>(made));
    CHECK_FALSE(connector.trying());
    auto accepted = soon([&] { return listener.accept(); });
    REQUIRE(std::get<Stream>(made).write("hello") == 5);
    const auto heard = soon([&] { return std::get<Stream>(accepted).read(100); });
    CHECK(std::get<std::string>(heard) == "hello");
}

TEST_CASE("a connector says when nothing listens") {
    std::uint16_t port = 0;
    {
        Listener gone;
        REQUIRE_FALSE(gone.open(0));
        port = gone.port();
    }
    Connector connector;
    // Loopback may refuse at once, or a moment later.
    if (connector.start(port)) return;
    CHECK(std::holds_alternative<Failed>(soon([&] { return connector.poll(); })));
    CHECK_FALSE(connector.trying());
}
