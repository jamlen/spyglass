#include <doctest/doctest.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "connection.h"

using namespace spyglass::msfs::client;

namespace {

/// What the test sees of a connection: what was sent, and what MSFS is to answer.
struct Wire {
    std::vector<Bytes> sent;
    Bytes arriving;
    bool open = true;
};

class FakeTransport final : public Transport {
  public:
    explicit FakeTransport(Wire& wire) : wire_(wire) {}
    bool send(Bytes packet) override {
        if (wire_.open) wire_.sent.push_back(std::move(packet));
        return wire_.open;
    }
    bool receive(Messages& into) override {
        into.add(wire_.arriving);
        wire_.arriving.clear();
        return wire_.open;
    }

  private:
    Wire& wire_;
};

struct Fixture {
    Wire wire;
    Client client{std::make_unique<FakeTransport>(wire), "Spyglass"};

    const Bytes& last() const { return wire.sent.back(); }

    template <class T>
    void arrive(const T& message) {
        const auto* bytes = reinterpret_cast<const std::byte*>(&message);
        wire.arriving.insert(wire.arriving.end(), bytes, bytes + sizeof message);
    }
};

template <class T>
T at(const Bytes& packet, std::size_t offset) {
    REQUIRE(packet.size() >= offset + sizeof(T));
    T value;
    std::memcpy(&value, packet.data() + offset, sizeof value);
    return value;
}

std::uint32_t u32(const Bytes& packet, std::size_t offset) { return at<std::uint32_t>(packet, offset); }

std::string text(const Bytes& packet, std::size_t offset) {
    return reinterpret_cast<const char*>(packet.data() + offset);
}

}  // namespace

TEST_CASE_FIXTURE(Fixture, "msfs client: it introduces itself as an MSFS 2024 client") {
    REQUIRE(wire.sent.size() == 1);
    const Bytes& hello = wire.sent[0];
    CHECK(hello.size() == 16 + 256 + 4 + 4 + 16);
    CHECK(u32(hello, 0) == hello.size());
    CHECK(u32(hello, 4) == 6);
    CHECK(u32(hello, 8) == 0xF0000001);
    CHECK(u32(hello, 12) == 0);
    CHECK(text(hello, 16) == "Spyglass");
    CHECK(text(hello, 16 + 256 + 4 + 1) == "RS");
    CHECK(u32(hello, 16 + 256 + 8) == 12);
}

TEST_CASE_FIXTURE(Fixture, "msfs client: each call has its own id, for an exception to name") {
    CHECK(msfsLastSentId(&client) == 0);
    CHECK(msfsCameraGet(&client, Referential::World));
    CHECK(msfsLastSentId(&client) == 1);
    CHECK(u32(last(), 12) == 1);
    CHECK(msfsSubscribeToCameraStatus(&client));
    CHECK(msfsLastSentId(&client) == 2);
    CHECK(u32(last(), 12) == 2);
    CHECK(last().size() == 16);
}

TEST_CASE_FIXTURE(Fixture, "msfs client: a camera pose") {
    Camera c{};
    c.x = 51.5;
    c.y = -0.5;
    c.z = 100;
    c.positionReferential = Referential::World;
    c.pitch = 2.5F;
    c.heading = 270;
    c.rotationReferential = Referential::World;
    c.fov = 0.5;
    CHECK(msfsCameraSet(&client, &c, kMaskRotation | kMaskReferential));
    CHECK(last().size() == 16 + 84 + 4);
    CHECK(u32(last(), 8) == 0xF0000062);
    CHECK(at<double>(last(), 16) == 51.5);
    CHECK(at<double>(last(), 24) == -0.5);
    CHECK(at<double>(last(), 32) == 100);
    CHECK(u32(last(), 40) == 2);
    CHECK(at<float>(last(), 72) == 2.5F);
    CHECK(at<float>(last(), 80) == 270);
    CHECK(u32(last(), 84) == 2);
    CHECK(at<double>(last(), 92) == 0.5);
    CHECK(u32(last(), 100) == 0x1B);
}

TEST_CASE_FIXTURE(Fixture, "msfs client: a data definition, with and without units") {
    CHECK(msfsAddToDataDefinition(&client, 7, "WING SPAN", "meters", DataType::Float64));
    CHECK(last().size() == 16 + 4 + 256 + 256 + 4 + 4 + 4);
    CHECK(u32(last(), 16) == 7);
    CHECK(text(last(), 20) == "WING SPAN");
    CHECK(text(last(), 276) == "meters");
    CHECK(u32(last(), 532) == 4);
    CHECK(u32(last(), 540) == 0xFFFFFFFF);
    CHECK(msfsAddToDataDefinition(&client, 7, "ATC ID", nullptr, DataType::String32));
    CHECK(text(last(), 276).empty());
    CHECK(u32(last(), 532) == 6);
}

TEST_CASE_FIXTURE(Fixture, "msfs client: a message for the label panel is sent whole") {
    const std::string message(10000, 'x');
    CHECK(msfsCallCommBus(&client, "Spyglass.Label", Broadcast::ToJs, message.c_str(), 10001));
    CHECK(last().size() == 16 + 256 + 4 + 4 + 10001);
    CHECK(text(last(), 16) == "Spyglass.Label");
    CHECK(u32(last(), 272) == 1);
    CHECK(u32(last(), 276) == 10001);
    CHECK(text(last(), 280) == message);
}

TEST_CASE_FIXTURE(Fixture, "msfs client: text too long for its field is cut, leaving a zero after it") {
    CHECK(msfsSubscribeToCommBus(&client, 1, std::string(300, 'x').c_str()));
    CHECK(last().size() == 16 + 4 + 256);
    CHECK(text(last(), 20) == std::string(255, 'x'));
}

TEST_CASE_FIXTURE(Fixture, "msfs client: messages arrive whole, however they were cut up") {
    EventMessage event{};
    event.size = sizeof event;
    event.id = static_cast<std::uint32_t>(MessageId::Event);
    event.event = 101;
    arrive(event);
    event.event = 102;
    arrive(event);
    const Bytes all = wire.arriving;
    wire.arriving.clear();

    std::vector<std::uint32_t> events;
    for (const std::byte b : all) {
        wire.arriving.push_back(b);
        const Message* m = nullptr;
        while (msfsNext(&client, &m) == Next::Got)
            events.push_back(static_cast<const EventMessage*>(m)->event);
    }
    CHECK(events == std::vector<std::uint32_t>{101, 102});
}

TEST_CASE_FIXTURE(Fixture, "msfs client: what came before MSFS went is still handed out") {
    Message quit{sizeof(Message), 6, static_cast<std::uint32_t>(MessageId::Quit)};
    arrive(quit);
    wire.open = false;
    const Message* m = nullptr;
    REQUIRE(msfsNext(&client, &m) == Next::Got);
    CHECK(m->id == 3);
    CHECK(msfsNext(&client, &m) == Next::Gone);
    CHECK_FALSE(msfsCameraGet(&client, Referential::World));
}

TEST_CASE_FIXTURE(Fixture, "msfs client: a message with a size that makes no sense ends the connection") {
    const Message* m = nullptr;
    SUBCASE("too small") { arrive(std::uint32_t{4}); }
    SUBCASE("too big") { arrive(std::uint32_t{0x7FFFFFFF}); }
    CHECK(msfsNext(&client, &m) == Next::Gone);
    CHECK(msfsNext(&client, &m) == Next::Gone);
}
