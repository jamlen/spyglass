#pragma once

#include <spdlog/spdlog.h>

#include <array>
#include <chrono>
#include <deque>
#include <string>
#include <vector>

#include "spyglass/tcp/listener.h"
#include "spyglass/websocket/connection.h"

namespace spyglass::app {

/// The browser extension's WebSocket on 127.0.0.1:52701 (ADR 0014), polled from the app's loop. Holds one
/// open connection; a new one replaces it once its handshake is accepted, so only the extension can.
class BrowserServer {
  public:
    /// The port the extension connects to.
    static constexpr unsigned short kPort = 52701;

    /// The extension's origins (ADR 0014 rule 2).
    static constexpr std::array kExtensionOrigins{
        // Loaded by hand: from the `key` in browser/static/manifest.json.
        "chrome-extension://cdbnhacfnafagddikckpjkmlnffnifff",
        // From the Chrome Web Store.
        "chrome-extension://lkjkfkbedllbpllgagpcmlhphldemonm",
    };

    /// Starts listening. A failure is logged and left in `failure()`: Spyglass works without the browser.
    explicit BrowserServer(spdlog::logger& log);
    BrowserServer(const BrowserServer&) = delete;
    BrowserServer& operator=(const BrowserServer&) = delete;

    /// What one poll found.
    struct Polled {
        /// The messages that arrived, in order.
        std::vector<std::string> messages;
        /// The open connection closed, and no other took its place.
        bool closed = false;
    };

    /// Accepts, reads and writes what it can without waiting.
    Polled poll(std::chrono::steady_clock::time_point now);

    /// Sends `text` to the extension, if it is connected.
    void send(const std::string& text);

    /// Why the browser can't connect, to show the user; empty if it can.
    const std::string& failure() const { return failure_; }

  private:
    struct Client {
        tcp::Stream stream;
        websocket::Connection connection;
        std::chrono::steady_clock::time_point since;
        std::string unsent;
        // The socket is closed or failed, so nothing more can be written.
        bool dead = false;
    };

    void acceptNew(std::chrono::steady_clock::time_point now);
    std::vector<std::string> read(Client& client);
    void write(Client& client);

    spdlog::logger& log_;
    tcp::Listener listener_;
    // Connections still shaking hands, or refused and being told so, and at the back the open one, if any.
    std::deque<Client> clients_;
    std::string failure_;
};

}  // namespace spyglass::app
