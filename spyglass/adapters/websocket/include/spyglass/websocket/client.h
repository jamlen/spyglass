#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/websocket/connection.h"

namespace spyglass::websocket {

/// The longest message a client takes. ChasePlane lists every view and airport in one.
inline constexpr std::size_t kMaxServerMessage = 16 * 1024 * 1024;

/// The client side of one WebSocket connection (RFC 6455), to listen to a program on this PC that serves one,
/// such as TrackAudio (ADR 0023).
/// As `Connection`, it does no I/O.
class Client {
  public:
    using State = Connection::State;
    /// Gives a new random number each time, for the handshake's key and the masks.
    using Random = std::function<std::uint32_t()>;

    /// Asks `host` ("127.0.0.1:49080") for the WebSocket at `path`: `takeOutput` has the request.
    Client(const std::string& host, const std::string& path, Random random);

    /// Takes in bytes read from the server, and returns the text messages they complete.
    std::vector<std::string> received(std::string_view bytes);

    /// Sends a text message, if the connection is open.
    void send(std::string_view text);

    /// Says goodbye, if the connection is open: a server may keep a connection that just goes quiet.
    void close();

    /// The bytes to write to the server since the last call.
    std::string takeOutput();

    /// Where the connection is.
    State state() const { return state_; }

    /// Why the handshake or the connection failed, for the log, starting with an error id. Empty while it is
    /// open and after the server closed it normally.
    const std::string& failure() const { return failure_; }

  private:
    // Reads the server's answer to the handshake once it has all arrived. False until then, and if it
    // refused.
    bool shakeHands();
    bool takeFrame(std::vector<std::string>& messages);
    void fail(std::string why);

    Random random_;
    std::string key_;
    State state_ = State::Handshake;
    std::string input_;
    // The parts so far of a message that comes in several.
    std::optional<std::string> parts_;
    std::string output_;
    std::string failure_;
};

}  // namespace spyglass::websocket
