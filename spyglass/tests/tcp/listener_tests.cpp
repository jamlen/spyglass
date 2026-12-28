#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include "spyglass/sockets/platform.h"
#include "spyglass/tcp/listener.h"

using namespace spyglass;
using namespace spyglass::tcp;

namespace {

// Tries `step` until it isn't Empty: loopback can take a moment.
template <class Step>
auto soon(Step step) {
    auto got = step();
    for (int i = 0; i < 200 && std::holds_alternative<Empty>(got); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        got = step();
    }
    return got;
}

// The browser's end: a plain blocking socket.
class Browser {
  public:
    explicit Browser(const Listener& listener) : socket_(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)) {
        const sockaddr_in there = sockets::loopback(listener.port());
        REQUIRE(connect(socket_, reinterpret_cast<const sockaddr*>(&there), sizeof there) == 0);
    }
    ~Browser() { close(); }
    Browser(const Browser&) = delete;
    Browser& operator=(const Browser&) = delete;

    void close() {
        if (socket_ != sockets::kNone) sockets::closeHandle(socket_);
        socket_ = sockets::kNone;
    }
    void send(std::string_view text) {
        REQUIRE(::send(socket_, text.data(), static_cast<sockets::Size>(text.size()), 0) ==
                static_cast<int>(text.size()));
    }
    // Everything until Spyglass closes the connection.
    std::string readAll() {
        std::string all;
        char buffer[256];
        for (;;) {
            const auto n = recv(socket_, buffer, sizeof buffer, 0);
            if (n <= 0) return all;
            all.append(buffer, static_cast<std::size_t>(n));
        }
    }

  private:
    sockets::Handle socket_;
};

Stream accepted(Listener& listener) {
    auto got = soon([&] { return listener.accept(); });
    REQUIRE(std::holds_alternative<Stream>(got));
    return std::move(std::get<Stream>(got));
}

}  // namespace

TEST_CASE("nothing waiting is empty") {
    Listener listener;
    REQUIRE_FALSE(listener.open(0));
    CHECK(std::holds_alternative<Empty>(listener.accept()));
}

TEST_CASE("a port in use says so") {
    Listener first, second;
    REQUIRE_FALSE(first.open(0));
    CHECK(second.open(first.port()).has_value());
    CHECK_FALSE(second.isOpen());
}

TEST_CASE("a connection reads what the other end sends") {
    Listener listener;
    REQUIRE_FALSE(listener.open(0));
    Browser browser(listener);
    Stream stream = accepted(listener);
    CHECK(std::holds_alternative<Empty>(stream.read(100)));
    browser.send("hello");
    const auto got = soon([&] { return stream.read(100); });
    REQUIRE(std::holds_alternative<std::string>(got));
    CHECK(std::get<std::string>(got) == "hello");
}

TEST_CASE("closing a connection still delivers what was written") {
    Listener listener;
    REQUIRE_FALSE(listener.open(0));
    Browser browser(listener);
    {
        Stream stream = accepted(listener);
        CHECK(stream.write("refused") == std::optional<std::size_t>(7));
    }
    CHECK(browser.readAll() == "refused");
}

TEST_CASE("a connection the other end closed reads as closed") {
    Listener listener;
    REQUIRE_FALSE(listener.open(0));
    Browser browser(listener);
    Stream stream = accepted(listener);
    browser.close();
    CHECK(std::holds_alternative<Closed>(soon([&] { return stream.read(100); })));
}

TEST_CASE("writing to a connection the other end closed fails, and doesn't end the program") {
    Listener listener;
    REQUIRE_FALSE(listener.open(0));
    Browser browser(listener);
    Stream stream = accepted(listener);
    browser.close();
    std::optional<std::size_t> written = 0;
    for (int i = 0; i < 200 && written; ++i) {
        written = stream.write("x");
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK_FALSE(written.has_value());
}

TEST_CASE("a listener closed while connected can listen on the same port again") {
    Listener listener;
    REQUIRE_FALSE(listener.open(0));
    const std::uint16_t port = listener.port();
    {
        Browser browser(listener);
        Stream stream = accepted(listener);
    }
    listener.close();
    CHECK_FALSE(listener.open(port).has_value());
}
