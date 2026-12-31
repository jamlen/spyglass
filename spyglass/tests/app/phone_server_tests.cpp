// Serving phones and tablets (ADR 0024), over real sockets on loopback only: a firewall may ask about others.
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>
#include <optional>
#include <thread>

#include "../support/app_fixtures.h"
#include "spyglass/app/controller.h"
#include "spyglass/app/phone_server.h"
#include "spyglass/sockets/platform.h"
#include "spyglass/tcp/connector.h"

using namespace spyglass;
using namespace spyglass::testing;
using app::PhoneServer;
using nlohmann::json;

namespace {

constexpr const char* kPage = "<meta content=\"font-src data:\">page";
const std::string kHost = "192.168.1.20:52706";

struct Served {
    PhoneServer server{kPage, [next = 42U]() mutable { return next++; }, 0, tcp::Reach::ThisPc};
    app::Clock::time_point now = kT0;

    Served() {
        server.turn(true);
        server.poll(now);
        REQUIRE(server.port() != 0);
    }
    void pass(std::chrono::milliseconds time) {
        now += time;
        server.poll(now);
    }
    std::string code() {
        server.newCode(now);
        return server.status(now).code.value();
    }
};

// A phone's browser.
class Phone {
  public:
    explicit Phone(Served& served) : served_(served) {
        REQUIRE_FALSE(connector_.start(served.server.port()));
        for (int i = 0; i < 400 && !stream_; ++i) {
            auto made = connector_.poll();
            if (auto* stream = std::get_if<tcp::Stream>(&made)) stream_ = std::move(*stream);
            std::this_thread::sleep_for(1ms);
        }
        REQUIRE(stream_);
    }

    void send(const std::string& bytes) {
        REQUIRE(stream_->write(bytes) == bytes.size());
        settle();
    }
    // Everything that arrives in a short while.
    std::string& settle() {
        for (int i = 0; i < 20; ++i) {
            served_.server.poll(served_.now);
            for (;;) {
                auto got = stream_->read(65536);
                if (std::holds_alternative<tcp::Closed>(got)) closed = true;
                const auto* bytes = std::get_if<std::string>(&got);
                if (!bytes) break;
                in += *bytes;
            }
            std::this_thread::sleep_for(1ms);
        }
        return in;
    }
    std::string get(const std::string& path, const std::string& host = kHost) {
        send("GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\n\r\n");
        return in;
    }
    void openSocket(const std::string& origin = "http://" + kHost) {
        send("GET /ws HTTP/1.1\r\nHost: " + kHost +
             "\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nOrigin: " + origin +
             "\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n");
    }
    // One short text message, masked with zeros.
    void say(const std::string& text) {
        REQUIRE(text.size() < 65536);
        std::string frame = "\x81";
        frame += static_cast<char>(0x80 | 126);
        frame += static_cast<char>(text.size() >> 8);
        frame += static_cast<char>(text.size() & 255);
        send(frame + std::string(4, '\0') + text);
    }
    void hello(json code, json key) {
        in.clear();
        say(json{{"v", 2}, {"type", "phoneHello"}, {"code", code}, {"key", key}}.dump());
    }
    // The first message with `type` in what arrived.
    std::optional<json> message(const std::string& type) const {
        for (auto at = in.find('{'); at != std::string::npos; at = in.find('{', at + 1)) {
            int depth = 0;
            for (auto end = at; end < in.size(); ++end) {
                depth += in[end] == '{' ? 1 : in[end] == '}' ? -1 : 0;
                if (depth != 0) continue;
                const auto parsed = json::parse(in.substr(at, end - at + 1), nullptr, false);
                if (parsed.is_object() && parsed.value("type", "") == type)
                    return std::optional<json>(std::in_place, parsed);
                break;
            }
        }
        return std::nullopt;
    }

    std::string in;
    bool closed = false;

  private:
    Served& served_;
    tcp::Connector connector_;
    std::optional<tcp::Stream> stream_;
};

protocol::UiState someState() {
    app::Controller c = connected();
    c.windowShown(true);
    return c.uiState(kT0 + 1s).value();
}

}  // namespace

TEST_CASE("a phone gets the page, which may connect to where it came from") {
    Served s;
    Phone phone(s);
    const auto got = phone.get("/?x");
    CHECK(got.starts_with("HTTP/1.1 200 OK"));
    CHECK(got.ends_with("font-src data:; connect-src ws://192.168.1.20:52706\">page"));
    CHECK(phone.closed);
}

TEST_CASE("only the page is served, and only to an address that is a number") {
    Served s;
    CHECK(Phone(s).get("/phone.txt").starts_with("HTTP/1.1 404"));
    for (const char* host :
         {"evil.example:52706", "", "1.2.3", "a.b.c.d", "192.168.1.20.example", "1.2.3.4:x"}) {
        CAPTURE(host);
        CHECK(Phone(s).get("/", host).starts_with("HTTP/1.1 403"));
    }
    Phone other(s);
    other.send("POST / HTTP/1.1\r\nHost: " + kHost + "\r\n\r\n");
    CHECK(other.in.starts_with("HTTP/1.1 400"));
}

TEST_CASE("another website's page can't connect") {
    Served s;
    Phone phone(s);
    phone.openSocket("http://evil.example");
    CHECK(phone.in.starts_with("HTTP/1.1 403"));
    CHECK(phone.closed);
}

TEST_CASE("a code pairs a phone, which later connects with its key") {
    Served s;
    const auto code = s.code();
    std::string key;
    {
        Phone phone(s);
        phone.openSocket();
        CHECK_FALSE(s.server.shown());
        phone.hello(code, nullptr);
        key = phone.message("phoneWelcome").value().at("key");
        CHECK(s.server.shown());
        CHECK(s.server.status(s.now).paired == 1);
    }
    s.pass(1ms);
    std::this_thread::sleep_for(20ms);
    s.pass(1ms);
    CHECK_FALSE(s.server.shown());
    Phone again(s);
    again.openSocket();
    again.hello(nullptr, key);
    CHECK(again.message("phoneWelcome").value().at("refused").is_null());
    CHECK(s.server.shown());

    s.server.forget();
    again.settle();
    CHECK(again.closed);
    CHECK_FALSE(s.server.shown());
    Phone stranger(s);
    stranger.openSocket();
    stranger.hello(nullptr, key);
    CHECK(stranger.message("phoneWelcome").value().at("refused").is_string());
    CHECK(stranger.closed);
}

TEST_CASE("a phone that isn't paired is sent nothing, and what it asks is dropped") {
    Served s;
    s.server.say("Spyglass started", {}, s.now);
    s.server.send(someState());
    Phone wrong(s);
    wrong.openSocket();
    wrong.hello("999999", nullptr);
    CHECK(wrong.message("phoneWelcome").value().at("refused").is_string());
    CHECK_FALSE(wrong.message("uiLog"));
    CHECK_FALSE(wrong.message("uiState"));
    Phone rude(s);
    rude.openSocket();
    rude.say(R"({"v":2,"type":"uiRequest"})");
    CHECK(rude.closed);
    CHECK(s.server.requests().empty());
}

TEST_CASE("one that says nothing is let go") {
    Served s;
    Phone phone(s);
    phone.openSocket();
    s.pass(PhoneServer::kHelloWait + 1s);
    phone.settle();
    CHECK(phone.closed);
}

TEST_CASE("a paired phone gets the state and the log without the code, and its requests get through") {
    Served s;
    s.server.say("Spyglass started", {}, s.now);
    const auto code = s.code();
    Phone phone(s);
    phone.openSocket();
    phone.hello(code, nullptr);
    CHECK(phone.message("uiLog").value().at("fresh") == true);
    auto state = someState();
    state.phone = protocol::UiPhone{.code = "123456"};
    s.server.send(state);
    phone.in.clear();
    phone.settle();
    CHECK(phone.message("uiState").value().at("phone").is_null());
    s.server.say("type " + s.code(), {}, s.now);
    phone.in.clear();
    phone.settle();
    CHECK_FALSE(phone.message("uiLog"));
    phone.say("anything");
    CHECK(s.server.requests() == std::vector<std::string>{"anything"});

    phone.in.clear();
    s.pass(PhoneServer::kStateAgain);
    phone.settle();
    CHECK(phone.message("uiState"));
}

TEST_CASE("two phones are both told") {
    Served s;
    Phone one(s), two(s);
    for (Phone* phone : {&one, &two}) {
        phone->openSocket();
        phone->hello(s.code(), nullptr);
    }
    CHECK(s.server.status(s.now).connected == 2);
    s.server.send(someState());
    for (Phone* phone : {&one, &two}) {
        phone->settle();
        CHECK(phone->message("uiState"));
    }
}

TEST_CASE("off, it doesn't listen, and it is kept between runs") {
    Served s;
    const auto code = s.code();
    Phone phone(s);
    phone.openSocket();
    phone.hello(code, nullptr);
    const auto kept = s.server.setting();
    CHECK(kept.starts_with("on "));
    s.server.turn(false);
    phone.settle();
    CHECK(phone.closed);
    CHECK(s.server.port() == 0);
    CHECK_FALSE(s.server.status(s.now).address);
    s.server.restore(kept);
    CHECK(s.server.setting() == kept);
}

TEST_CASE("phone on, off and forget are answered, and only on the PC") {
    PhoneServer server(kPage, [] { return 42U; }, 0, tcp::Reach::ThisPc);
    app::Controller c = connected();
    c.usePhones(server);
    using Ask = console::Phone::Ask;
    const auto ask = [&](Ask what) { return c.command(console::Phone{what}, kT0); };
    CHECK(ask(Ask::Off) == Lines{"phone already off"});
    CHECK(ask(Ask::Code) == Lines{"phone off: type phone on to use a phone or tablet"});
    ask(Ask::On);
    CHECK(server.status(kT0).on);
    CHECK(server.status(kT0).code == "000042");
    c.windowShown(true);
    CHECK(c.uiState(kT0 + 1s)->phone->code == "000042");
    for (const char* refused : {"phone off", "ui on", "quit", "position export all"}) {
        const protocol::UiRequest request{.command = refused,
                                          .id = 5,
                                          .type = protocol::UiRequestType::UI_REQUEST,
                                          .v = protocol::schema::kLinkVersion};
        CHECK(c.received(request, kT0, app::UiFrom::Phone).back() == "that can only be done on your PC");
    }
    CHECK_FALSE(c.quitting());
    ask(Ask::Off);
    CHECK_FALSE(server.status(kT0).on);
}

TEST_CASE("a phone has the map's aircraft looked for even if the window hides its map") {
    app::Controller c = holding();
    c.restoreMap("1 3 5 20 20 hidden");
    c.windowShown(true);
    CHECK(c.nearbyNm() == app::kNearbyNm);
    c.windowShown(true, true);
    CHECK(c.nearbyNm() == 30);
}

TEST_CASE("only home addresses are heard") {
    for (const std::uint32_t home :
         {0x7F000001U, 0x0A000001U, 0xAC1F0001U, 0xC0A80114U, 0xA9FE0101U, 0x64400001U})
        CHECK(tcp::isHome(home));
    for (const std::uint32_t away : {0x08080808U, 0xAC200001U, 0xC0A90001U, 0x64800001U, 0U})
        CHECK_FALSE(tcp::isHome(away));
}
