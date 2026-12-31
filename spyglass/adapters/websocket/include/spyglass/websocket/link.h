#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "spyglass/tcp/connector.h"
#include "spyglass/tcp/listener.h"
#include "spyglass/websocket/client.h"

namespace spyglass::websocket {

/// How long to wait before trying to connect again.
inline constexpr std::chrono::steady_clock::duration kRetry = std::chrono::seconds(5);

/// How long an attempt may take, until the handshake is done.
inline constexpr std::chrono::steady_clock::duration kPatience = std::chrono::seconds(5);

/// The connection to a program on this PC that serves a WebSocket, such as TrackAudio (ADR 0023) or
/// ChasePlane (ADR 0025), polled from the app's loop, which it never holds up.
class Link {
  public:
    using Clock = std::chrono::steady_clock;

    /// `path` starts with a slash.
    Link(std::uint16_t port, std::string path) : port_(port), path_(std::move(path)) {}
    ~Link() { disconnect(); }
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    /// What one poll found.
    struct Polled {
        /// The messages that arrived, in order.
        std::vector<std::string> messages;
        /// What went wrong with a connection, for the log. Not that the program isn't running.
        std::string failure;
    };

    /// Connects, reads and writes what it can without waiting, and tries again after a failure. When not
    /// `wanted`, it disconnects.
    Polled poll(bool wanted, Clock::time_point now);

    /// Sends a text message if connected: the next poll, or `poll(false, …)`, writes it.
    void send(std::string_view text);

    /// Whether the program is connected; nothing until the first attempt has ended.
    std::optional<bool> connected() const { return connected_; }

  private:
    void begin(Clock::time_point now);
    void read(Polled& polled);
    void write();
    void lost(Clock::time_point now);
    void disconnect();

    std::uint16_t port_;
    std::string path_;
    // Before `stream_`, which mustn't outlive it.
    tcp::Connector connector_;
    std::optional<tcp::Stream> stream_;
    std::optional<websocket::Client> client_;
    std::string unsent_;
    std::optional<bool> connected_;
    // The socket is closed or failed.
    bool dead_ = false;
    Clock::time_point triedAt_{};
    std::optional<Clock::time_point> retryAt_;
};

}  // namespace spyglass::websocket
