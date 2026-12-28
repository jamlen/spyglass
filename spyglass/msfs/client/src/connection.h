// SPDX-License-Identifier: LGPL-3.0-or-later
// Ported from node-simconnect (https://github.com/EvenAR/node-simconnect); see ../README.md.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "packets.h"
#include "spyglass/msfs/client/client.h"

namespace spyglass::msfs::client {

/// Carries bytes to and from MSFS. Neither call waits.
class Transport {
  public:
    virtual ~Transport() = default;
    /// Queues one packet. False once the connection has gone.
    virtual bool send(Bytes packet) = 0;
    /// Adds what has arrived to `into`. False once the connection has gone.
    virtual bool receive(Messages& into) = 0;
};

/// The pipe to MSFS on this PC, or null if MSFS isn't there. Destroying it sends what is waiting first.
std::unique_ptr<Transport> openPipe();

/// The calls Spyglass makes, over `transport`.
class Connection {
  public:
    Connection(std::unique_ptr<Transport> transport, std::string_view name);

    Next next(const Message*& message);
    std::uint32_t lastSentId() const { return sent_ - 1; }
    /// Sends `packet`, giving it the next id.
    bool send(const Packet& packet);

  private:
    std::unique_ptr<Transport> transport_;
    Messages messages_;
    std::uint32_t sent_ = 0;
};

}  // namespace spyglass::msfs::client

/// What the C functions hand out.
struct spyglass::msfs::client::Client : spyglass::msfs::client::Connection {
    using Connection::Connection;
};
