#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "spyglass/sockets/handle.h"

/// Non-blocking TCP on 127.0.0.1, or to the home network, the same on Windows, Mac and Linux.
namespace spyglass::tcp {

/// Nothing is waiting.
struct Empty {};
/// The other end closed or reset the connection.
struct Closed {};
/// The operating system's error number.
struct Failed {
    int error = 0;
};

/// One accepted connection. Closing it still delivers what was written.
class Stream {
  public:
    explicit Stream(sockets::Handle accepted) : socket_(accepted) {}
    ~Stream();
    Stream(Stream&& other) noexcept;
    Stream& operator=(Stream&& other) noexcept;

    /// What has arrived, up to `maxBytes`.
    std::variant<Empty, std::string, Closed> read(std::size_t maxBytes);

    /// Sends the start of `bytes` and returns how many it took: 0 when it can take none now. Nothing once
    /// the connection is closed.
    std::optional<std::size_t> write(std::string_view bytes);

  private:
    sockets::Handle socket_;
};

/// Who a `Listener` hears.
enum class Reach {
    /// Programs on this PC, through 127.0.0.1.
    ThisPc,
    /// Devices on the home network too (ADR 0024 rule 5): one with a public address is dropped.
    HomeNetwork,
};

/// Whether an IPv4 address, such as 0xC0A80101 for 192.168.1.1, is this PC's own or a private network's.
bool isHome(std::uint32_t address);

/// This PC's address on its home network, such as `192.168.1.20`; nothing if it has none.
std::optional<std::string> homeAddress();

class Listener {
  public:
    Listener() = default;
    ~Listener() { close(); }
    Listener(const Listener&) = delete;
    Listener& operator=(const Listener&) = delete;

    /// Listens on `port` (0: any), which no other program may share. The error, if it can't.
    std::optional<Failed> open(std::uint16_t port, Reach reach = Reach::ThisPc);
    void close();
    bool isOpen() const { return socket_ != sockets::kNone; }

    /// The next connection waiting. It must not outlive the listener.
    std::variant<Empty, Stream, Failed> accept();

    /// The port it listens on; 0 when closed.
    std::uint16_t port() const;

  private:
    sockets::Handle socket_ = sockets::kNone;
};

}  // namespace spyglass::tcp
