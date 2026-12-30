#pragma once

#include <spdlog/spdlog.h>

#include <chrono>
#include <deque>
#include <string>
#include <vector>

#include "spyglass/tcp/listener.h"
#include "spyglass/websocket/connection.h"

namespace spyglass::app {

/// Which program a `WebSocketServer` is for.
struct Client {
    /// The TCP port it connects to, on 127.0.0.1.
    unsigned short port;
    /// The `Origin`s it is known by: any other is refused, so no web page can connect.
    std::vector<std::string> origins;
    /// Its name in messages to the user, and in the log's ids.
    std::string name, id;
};

/// The browser extension (ADR 0014 rules 1 and 2).
inline const Client kBrowserExtension{.port = 52701,
                                      .origins =
                                          {// Loaded by hand: from the `key` in browser/static/manifest.json.
                                           "chrome-extension://cdbnhacfnafagddikckpjkmlnffnifff",
                                           // From the Chrome Web Store.
                                           "chrome-extension://lkjkfkbedllbpllgagpcmlhphldemonm"},
                                      .name = "browser extension",
                                      .id = "BROWSER"};

/// The Stream Deck plugin (ADR 0022 rule 2).
inline const Client kStreamDeck{.port = 52704,
                                .origins = {"streamdeck://app.simspyglass.spyglass"},
                                .name = "Stream Deck plugin",
                                .id = "DECK"};

/// The same plugin in Mirabox's Stream Dock and the software made from it, such as SOOMFON's. Its own port,
/// so that neither takes the other's connection.
inline const Client kStreamDock{.port = 52705,
                                .origins = {"streamdeck://app.simspyglass.spyglass"},
                                .name = "Stream Dock plugin",
                                .id = "DOCK"};

/// A WebSocket on loopback for one program, polled from the app's loop. Holds one open connection; a new one
/// replaces it once its handshake is accepted, so only that program can.
class WebSocketServer {
  public:
    /// Starts listening. A failure is logged and left in `failure()`: Spyglass works without that program.
    WebSocketServer(spdlog::logger& log, Client client);
    WebSocketServer(const WebSocketServer&) = delete;
    WebSocketServer& operator=(const WebSocketServer&) = delete;

    /// What one poll found.
    struct Polled {
        /// The messages that arrived, in order.
        std::vector<std::string> messages;
        /// The open connection closed, and no other took its place.
        bool closed = false;
    };

    /// Accepts, reads and writes what it can without waiting.
    Polled poll(std::chrono::steady_clock::time_point now);

    /// Sends `text` to the program, if it is connected.
    void send(const std::string& text);

    /// Why it can't connect, to show the user; empty if it can.
    const std::string& failure() const { return failure_; }

  private:
    struct Peer {
        tcp::Stream stream;
        websocket::Connection connection;
        std::chrono::steady_clock::time_point since;
        std::string unsent;
        // The socket is closed or failed, so nothing more can be written.
        bool dead = false;
    };

    void acceptNew(std::chrono::steady_clock::time_point now);
    std::vector<std::string> read(Peer& client);
    void write(Peer& client);

    spdlog::logger& log_;
    Client client_;
    tcp::Listener listener_;
    // Connections still shaking hands, or refused and being told so, and at the back the open one, if any.
    std::deque<Peer> clients_;
    std::string failure_;
};

}  // namespace spyglass::app
