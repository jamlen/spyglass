#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "spyglass/sockets/handle.h"

/// Non-blocking UDP on 127.0.0.1 (ADR 0002 rule 1), the same on Windows, Mac and Linux.
namespace spyglass::udp {

/// A port on this computer.
struct Peer {
    std::uint16_t port = 0;
};

struct Datagram {
    std::string text;
    Peer from;
};
/// One arrived that was over the size asked for, and was dropped.
struct TooLarge {};
/// Nothing is waiting.
struct Empty {};
/// The operating system's error number.
struct Failed {
    int error = 0;
};
using Received = std::variant<Empty, Datagram, TooLarge, Failed>;

class Loopback {
  public:
    Loopback() = default;
    ~Loopback() { close(); }
    Loopback(const Loopback&) = delete;
    Loopback& operator=(const Loopback&) = delete;

    /// Binds to `port` (0: any). The error, if it can't.
    std::optional<Failed> open(std::uint16_t port);
    void close();

    std::optional<Failed> send(std::string_view datagram, Peer to);

    /// The next datagram waiting, of at most `maxBytes`. Those from other computers are skipped.
    Received receive(std::size_t maxBytes);

    /// The port it is bound to; 0 when closed.
    std::uint16_t port() const;

  private:
    sockets::Handle socket_ = sockets::kNone;
};

}  // namespace spyglass::udp
