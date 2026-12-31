#pragma once

#include <cstdint>
#include <optional>
#include <variant>

#include "spyglass/sockets/handle.h"
#include "spyglass/tcp/listener.h"

namespace spyglass::tcp {

/// Connects to a program listening on 127.0.0.1, without waiting for it.
class Connector {
  public:
    Connector() = default;
    ~Connector();
    Connector(const Connector&) = delete;
    Connector& operator=(const Connector&) = delete;

    /// Starts connecting to `port`, in place of any earlier attempt. The error, if it can't.
    std::optional<Failed> start(std::uint16_t port);

    /// The connection once it is made, `Empty` until then and after, or why it wasn't. It must not outlive
    /// the connector.
    std::variant<Empty, Stream, Failed> poll();

    /// Whether an attempt is under way.
    bool trying() const { return socket_ != sockets::kNone; }

    /// Gives the attempt up.
    void cancel();

  private:
    sockets::Handle socket_ = sockets::kNone;
    // Winsock was started, and is stopped with this.
    bool started_ = false;
};

}  // namespace spyglass::tcp
