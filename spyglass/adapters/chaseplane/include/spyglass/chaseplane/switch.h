#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace spyglass::chaseplane {

/// The TCP port and path ChasePlane's bridge serves its WebSocket on.
inline constexpr std::uint16_t kPort = 8652;
inline constexpr const char* kPath = "/";

using Clock = std::chrono::steady_clock;

/// How long after asking ChasePlane to turn off to take the camera, once it says it did. Another program that
/// was seen to take the camera after turning it off waited this long.
inline constexpr Clock::duration kSettle = std::chrono::milliseconds(1500);

/// The longest an acquire waits for ChasePlane, or for finding out whether it runs. Within
/// `app::kConfirmWait`, after which the user is told the sim didn't answer.
inline constexpr Clock::duration kPatience = std::chrono::seconds(3);

/// Turns ChasePlane off while Spyglass has MSFS's camera, and on again afterwards (ADR 0025). It leaves
/// alone a ChasePlane that the user turned off, or turned on again themselves.
class Switch {
  public:
    /// What to do after a step.
    struct Step {
        /// Messages to send ChasePlane, in order.
        std::vector<std::string> send;
        /// What to show the user.
        std::vector<std::string> lines;
        /// What went wrong, for the log.
        std::vector<std::string> errors;
    };

    /// `wanted`: Spyglass has MSFS's camera or asks for it. `connected`: as `websocket::Link::connected`.
    /// `messages`: those that arrived since the last step.
    Step step(bool wanted, std::optional<bool> connected, const std::vector<std::string>& messages,
              Clock::time_point now);

    /// Whether Spyglass may ask MSFS for the camera now. Once true, it stays so until the camera is let go.
    bool ready() const { return ready_; }

    /// Whether ChasePlane is off because of Spyglass, so the connection to it is still needed.
    bool owes() const { return ours_; }

    /// Spyglass is closing: what to send ChasePlane first.
    std::vector<std::string> finish();

  private:
    // Where asking ChasePlane to turn off stands, for this hold of the camera.
    enum class Asked { No, Waiting, Done, Failed };

    void hear(std::string_view message, Step& out);
    void isOn(bool on);
    std::string request(bool on);
    bool mayTake(Clock::time_point now) const;

    bool wanted_ = false;
    bool ready_ = true;
    Clock::time_point wantedAt_{};
    // ChasePlane answered the greeting, so it takes requests.
    bool greeted_ = false;
    bool connected_ = false;
    // Whether ChasePlane is on, once it said.
    std::optional<bool> on_;
    Asked asked_ = Asked::No;
    Clock::time_point askedAt_{};
    // Spyglass turned it off, and is to turn it on again.
    bool ours_ = false;
    std::int64_t requests_ = 0;
    std::string offRequest_;
};

}  // namespace spyglass::chaseplane
