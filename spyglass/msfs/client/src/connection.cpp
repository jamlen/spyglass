// SPDX-License-Identifier: LGPL-3.0-or-later
// Ported from node-simconnect (https://github.com/EvenAR/node-simconnect); see ../README.md.
#include "connection.h"

#include <array>
#include <utility>

namespace spyglass::msfs::client {

namespace {

constexpr std::size_t kText = 256;
constexpr std::size_t kCameraName = 2048;
constexpr std::uint32_t kUnused = 0xFFFFFFFF;

std::string_view orEmpty(const char* text) { return text ? std::string_view(text) : std::string_view(); }

}  // namespace

Connection::Connection(std::unique_ptr<Transport> transport, std::string_view name)
    : transport_(std::move(transport)) {
    // The version of MSFS 2024's own client, as node-simconnect gives it; "RS" is its protocol's name.
    constexpr std::array marker{std::byte{0}, std::byte{'R'}, std::byte{'S'}, std::byte{0}};
    send(Packet(0x01)
             .text(name, kText)
             .number(0u)
             .bytes(marker)
             .number(12u)
             .number(2u)
             .number(282174u)
             .number(999u));
}

Next Connection::next(const Message*& message) {
    auto whole = messages_.next();
    if (!whole && !messages_.broken()) {
        // What came before the connection went is still handed out.
        const bool open = transport_->receive(messages_);
        whole = messages_.next();
        if (!whole && !open) return Next::Gone;
    }
    if (messages_.broken()) return Next::Gone;
    if (!whole) return Next::None;
    message = reinterpret_cast<const Message*>(whole->data());
    return Next::Got;
}

bool Connection::send(const Packet& packet) { return transport_->send(packet.build(sent_++)); }

Client* msfsOpen(const char* name) {
    auto pipe = openPipe();
    return pipe ? new Client(std::move(pipe), orEmpty(name)) : nullptr;
}

void msfsClose(Client* client) { delete client; }

Next msfsNext(Client* client, const Message** message) { return client->next(*message); }

std::uint32_t msfsLastSentId(const Client* client) { return client->lastSentId(); }

bool msfsAddToDataDefinition(Client* client, std::uint32_t definition, const char* variable,
                             const char* units, DataType type) {
    return client->send(Packet(0x0C)
                            .number(definition)
                            .text(orEmpty(variable), kText)
                            .text(orEmpty(units), kText)
                            .number(static_cast<std::uint32_t>(type))
                            .number(0.0f)
                            .number(kUnused));
}

bool msfsRequestData(Client* client, std::uint32_t request, std::uint32_t definition, std::uint32_t object,
                     Period period) {
    // The last four, all 0: flags, origin, interval and limit.
    return client->send(Packet(0x0E)
                            .number(request)
                            .number(definition)
                            .number(object)
                            .number(static_cast<std::uint32_t>(period))
                            .number(0u)
                            .number(0u)
                            .number(0u)
                            .number(0u));
}

bool msfsRequestDataByType(Client* client, std::uint32_t request, std::uint32_t definition,
                           std::uint32_t radiusM, ObjectType type) {
    return client->send(Packet(0x0F)
                            .number(request)
                            .number(definition)
                            .number(radiusM)
                            .number(static_cast<std::uint32_t>(type)));
}

bool msfsMapEvent(Client* client, std::uint32_t event) {
    return client->send(Packet(0x04).number(event).text("", kText));
}

bool msfsAddEventToGroup(Client* client, std::uint32_t group, std::uint32_t event) {
    return client->send(Packet(0x07).number(group).number(event).number(0u));
}

bool msfsSetGroupPriority(Client* client, std::uint32_t group, std::uint32_t priority) {
    return client->send(Packet(0x09).number(group).number(priority));
}

bool msfsMapInput(Client* client, std::uint32_t inputGroup, const char* input, std::uint32_t down,
                  std::uint32_t up) {
    // The events carry no value, and other clients still get the keys.
    return client->send(Packet(0x4D)
                            .number(inputGroup)
                            .text(orEmpty(input), kText)
                            .number(down)
                            .number(0u)
                            .number(up)
                            .number(0u)
                            .number(0u));
}

bool msfsSetInputGroupPriority(Client* client, std::uint32_t inputGroup, std::uint32_t priority) {
    return client->send(Packet(0x12).number(inputGroup).number(priority));
}

bool msfsSetInputGroupOn(Client* client, std::uint32_t inputGroup, bool on) {
    return client->send(Packet(0x15).number(inputGroup).number(on ? 1u : 0u));
}

bool msfsCameraAcquire(Client* client, const char* name) {
    return client->send(Packet(0x5F).text(orEmpty(name), kCameraName));
}

bool msfsCameraRelease(Client* client, const char* definition) {
    return client->send(Packet(0x60).text(orEmpty(definition), kCameraName));
}

bool msfsCameraSet(Client* client, const Camera* camera, std::uint32_t mask) {
    return client->send(Packet(0x62).bytes(std::as_bytes(std::span(camera, 1))).number(mask));
}

bool msfsCameraGet(Client* client, Referential referential) {
    return client->send(Packet(0x63).number(static_cast<std::uint32_t>(referential)));
}

bool msfsSubscribeToCameraStatus(Client* client) { return client->send(Packet(0x66)); }

bool msfsSubscribeToCommBus(Client* client, std::uint32_t event, const char* name) {
    return client->send(Packet(0x6A).number(event).text(orEmpty(name), kText));
}

bool msfsCallCommBus(Client* client, const char* name, Broadcast to, const char* data, std::uint32_t size) {
    return client->send(Packet(0x6C)
                            .text(orEmpty(name), kText)
                            .number(static_cast<std::uint32_t>(to))
                            .number(size)
                            .bytes(std::as_bytes(std::span(data, size))));
}

}  // namespace spyglass::msfs::client
