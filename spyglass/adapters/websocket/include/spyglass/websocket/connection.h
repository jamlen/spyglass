#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

/// The server side of one WebSocket connection (RFC 6455), for the browser link (ADR 0014 rule 8). It does
/// no I/O: the caller feeds it the bytes it reads, and writes the bytes it gives.
namespace spyglass::websocket {

/// The largest opening handshake accepted.
inline constexpr std::size_t kMaxHandshake = 8 * 1024;

/// The largest message accepted.
inline constexpr std::size_t kMaxMessage = 64 * 1024;

/// One client's connection, from its opening handshake to its close.
class Connection {
  public:
    /// Where the connection is.
    enum class State {
        /// The client's opening handshake hasn't all arrived.
        Handshake,
        /// Text messages pass both ways.
        Open,
        /// Refused, failed or closed: write what `takeOutput` gives, then close the socket.
        Closed,
    };

    /// Only a client whose `Origin` is exactly one of `origins` is accepted (ADR 0014 rule 2).
    explicit Connection(std::vector<std::string> origins) : origins_(std::move(origins)) {}

    /// Takes in bytes read from the client, and returns the text messages they complete.
    std::vector<std::string> received(std::string_view bytes);

    /// Sends `text`, which must be UTF-8, as one message. Nothing unless the connection is open.
    void send(std::string_view text);

    /// The bytes to write to the client since the last call.
    std::string takeOutput();

    /// Where the connection is.
    State state() const { return state_; }

    /// Why the connection was refused or failed, for the log, starting with an error id. Empty while it is
    /// open and after the client closed it normally.
    const std::string& failure() const { return failure_; }

  private:
    // Answers the handshake once it has all arrived. False until then, and if it was refused.
    bool shakeHands();
    // Refuses the handshake with an HTTP `status`, such as "403 Forbidden".
    void refuse(const char* status, std::string why);
    // Closes an open connection with a close `code` (RFC 6455 section 7.4.1).
    void fail(std::uint16_t code, std::string why);
    // Takes one whole frame from the input, if there is one, adding a text message to `messages`.
    bool takeFrame(std::vector<std::string>& messages);
    void sendFrame(std::uint8_t opcode, std::string_view payload);

    std::vector<std::string> origins_;
    State state_ = State::Handshake;
    std::string input_;
    std::string output_;
    std::string failure_;
};

}  // namespace spyglass::websocket
