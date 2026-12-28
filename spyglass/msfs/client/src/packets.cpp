// SPDX-License-Identifier: LGPL-3.0-or-later
// Ported from node-simconnect (https://github.com/EvenAR/node-simconnect); see ../README.md.
#include "packets.h"

#include <algorithm>
#include <cstring>

#include "spyglass/msfs/client/client.h"

namespace spyglass::msfs::client {

namespace {

/// MSFS 2024's protocol, the first with the camera calls.
constexpr std::uint32_t kProtocol = 6;
constexpr std::uint32_t kCallFlag = 0xF0000000;
constexpr std::size_t kSizeAt = 0;
constexpr std::size_t kSendIdAt = 12;
/// Far more than MSFS sends in one message.
constexpr std::uint32_t kMaxMessage = 16 * 1024 * 1024;

}  // namespace

Packet::Packet(std::uint32_t call) {
    number(std::uint32_t{0}).number(kProtocol).number(kCallFlag | call).number(std::uint32_t{0});
}

Packet& Packet::number(std::uint32_t value) { return bytes(std::as_bytes(std::span(&value, 1))); }

Packet& Packet::number(float value) { return bytes(std::as_bytes(std::span(&value, 1))); }

Packet& Packet::bytes(std::span<const std::byte> value) {
    bytes_.insert(bytes_.end(), value.begin(), value.end());
    return *this;
}

Packet& Packet::text(std::string_view value, std::size_t size) {
    const std::string_view kept = value.substr(0, size - 1);
    bytes(std::as_bytes(std::span(kept)));
    bytes_.resize(bytes_.size() + size - kept.size());
    return *this;
}

Bytes Packet::build(std::uint32_t sendId) const {
    Bytes built = bytes_;
    const auto size = static_cast<std::uint32_t>(built.size());
    std::memcpy(built.data() + kSizeAt, &size, sizeof size);
    std::memcpy(built.data() + kSendIdAt, &sendId, sizeof sendId);
    return built;
}

void Messages::add(std::span<const std::byte> arrived) {
    bytes_.erase(bytes_.begin(), bytes_.begin() + static_cast<std::ptrdiff_t>(read_));
    read_ = 0;
    bytes_.insert(bytes_.end(), arrived.begin(), arrived.end());
}

std::optional<std::span<const std::byte>> Messages::next() {
    const auto waiting = std::span<const std::byte>(bytes_).subspan(read_);
    std::uint32_t size = 0;
    if (broken_ || waiting.size() < sizeof size) return std::nullopt;
    std::memcpy(&size, waiting.data(), sizeof size);
    if (size < sizeof(Message) || size > kMaxMessage) {
        broken_ = true;
        return std::nullopt;
    }
    if (waiting.size() < size) return std::nullopt;
    read_ += size;
    return waiting.first(size);
}

}  // namespace spyglass::msfs::client
