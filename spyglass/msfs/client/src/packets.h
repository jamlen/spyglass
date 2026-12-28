// SPDX-License-Identifier: LGPL-3.0-or-later
// Ported from node-simconnect (https://github.com/EvenAR/node-simconnect); see ../README.md.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace spyglass::msfs::client {

using Bytes = std::vector<std::byte>;

/// Builds one call: a 16-byte header (size, protocol, call, send id), then its parameters.
class Packet {
  public:
    explicit Packet(std::uint32_t call);

    Packet& number(std::uint32_t value);
    Packet& number(float value);
    Packet& bytes(std::span<const std::byte> value);
    /// Text in a field of `size` bytes, cut to leave a zero after it.
    Packet& text(std::string_view value, std::size_t size);

    /// The finished packet.
    Bytes build(std::uint32_t sendId) const;

  private:
    Bytes bytes_;
};

/// Cuts the bytes that arrive into messages, each starting with its size.
class Messages {
  public:
    void add(std::span<const std::byte> arrived);
    /// The next whole message, which lasts until the next call of `add` or `next`.
    std::optional<std::span<const std::byte>> next();
    /// Whether a size made no sense: nothing after it can be read.
    bool broken() const { return broken_; }

  private:
    Bytes bytes_;
    std::size_t read_ = 0;
    bool broken_ = false;
};

}  // namespace spyglass::msfs::client
