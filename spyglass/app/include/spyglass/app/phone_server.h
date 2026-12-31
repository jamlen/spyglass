#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "spyglass/app/pairing.h"
#include "spyglass/app/phones.h"
#include "spyglass/protocol/messages.h"
#include "spyglass/tcp/listener.h"
#include "spyglass/websocket/connection.h"

namespace spyglass::app {

/// Serves Spyglass's page to phones and tablets on the home network, and passes messages between them and the
/// camera's loop (ADR 0024). `poll` does its work, on a thread of its own once `start`ed; the rest is for
/// the loop, and never waits for a device.
class PhoneServer : public Phones {
  public:
    using WallClock = std::chrono::system_clock;

    static constexpr std::uint16_t kPort = 52706;
    /// The most lines of the log kept for a page that loads.
    static constexpr std::size_t kMostLines = 500;
    /// The most connections at once, paired or not.
    static constexpr std::size_t kMostPeers = 16;
    /// How long a connection may take to ask for the page, or to send its key.
    static constexpr auto kHelloWait = std::chrono::seconds(10);
    /// The state is sent this often even if nothing changed, so that a page knows it is still connected.
    static constexpr auto kStateAgain = std::chrono::seconds(5);
    /// A device that takes nothing for this long is gone.
    static constexpr auto kStuckFor = std::chrono::seconds(15);

    /// `page` outlives this.
    PhoneServer(std::string_view page, Pairing::Random random, std::uint16_t port = kPort,
                tcp::Reach reach = tcp::Reach::HomeNetwork);
    ~PhoneServer() override;
    PhoneServer(const PhoneServer&) = delete;
    PhoneServer& operator=(const PhoneServer&) = delete;

    /// Has a thread of its own `poll`.
    void start();
    /// Accepts, reads and writes what it can without waiting.
    void poll(Clock::time_point now);
    /// The port it listens on; 0 when it doesn't.
    std::uint16_t port() const { return listener_.port(); }

    PhoneStatus status(Clock::time_point now) override;
    void turn(bool on) override;
    void newCode(Clock::time_point now) override;
    void forget() override;

    /// Whether a device is connected, and so wants states.
    bool shown();
    /// The terminal showed `line`. One with the code in it isn't passed on.
    void say(const std::string& line, WallClock::time_point at, Clock::time_point now);
    /// A newer state. How to pair is left out of it.
    void send(protocol::UiState state);
    /// The requests since the last call, as the pages sent them.
    std::vector<std::string> requests();

    /// Whether it is on, and the devices paired, to keep between runs.
    std::string setting();
    /// Takes them from the run before.
    void restore(const std::string& setting);

  private:
    struct Peer {
        tcp::Stream stream;
        Clock::time_point since;
        // What it asks for, until all of that has arrived.
        std::string head;
        // Its WebSocket, if it asked for one.
        std::optional<websocket::Connection> connection;
        // The key it connected with. Empty until then.
        std::string key;
        std::string unsent;
        // When it last took some of `unsent`, or there was none.
        Clock::time_point tookAt;
        // To be closed once `unsent` is gone, or at once.
        bool closing = false, dead = false;
        // The state and the line of the log it had last.
        std::uint64_t state = 0, line = 0;
        Clock::time_point stateAt;
    };

    void listen(Clock::time_point now);
    void read(Peer& peer, Clock::time_point now);
    void answer(Peer& peer, Clock::time_point now);
    void take(Peer& peer, const std::string& message, Clock::time_point now);
    void tell(Peer& peer, Clock::time_point now);
    void write(Peer& peer, Clock::time_point now);

    const std::string_view page_;
    const std::uint16_t port_;
    const tcp::Reach reach_;
    // Names this run, for pages that outlive it.
    const std::string run_;

    // For `poll` only.
    tcp::Listener listener_;
    std::vector<Peer> peers_;
    Clock::time_point listenAt_{};

    std::mutex mutex_;
    std::condition_variable turned_;
    bool stop_ = false;
    bool on_ = false;
    std::optional<std::string> failure_;
    std::optional<std::string> address_;
    Clock::time_point addressAt_{};
    Pairing pairing_;
    int connected_ = 0;
    std::deque<protocol::UiLogLine> lines_;
    // How many lines and states there have been.
    std::uint64_t said_ = 0, sent_ = 0;
    std::string state_;
    std::vector<std::string> requests_;

    std::thread thread_;
};

}  // namespace spyglass::app
