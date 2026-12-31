#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <vector>

#include "spyglass/rig/callsign.h"
#include "spyglass/session/ownership.h"

namespace spyglass::session {

/// The shortest time the camera stays with an aircraft that spoke, before it goes to the next, in seconds:
/// until `voice <seconds>` sets another, and the shortest and longest it takes.
inline constexpr double kVoiceStaySeconds = 4;
inline constexpr double kShortestVoiceStaySeconds = 1;
inline constexpr double kLongestVoiceStaySeconds = 60;

/// How long after a transmission ended the camera may still go to its aircraft: one that spoke while the
/// camera had to stay with another.
inline constexpr ownership::Clock::duration kVoiceWait = std::chrono::seconds(3);

/// The longest a transmission counts without its end being heard, which can be missed.
inline constexpr ownership::Clock::duration kVoiceLongest = std::chrono::seconds(60);

/// An aircraft starting or ending a transmission on a frequency the user hears.
struct Transmission {
    rig::Callsign callsign;
    std::int64_t frequencyHz = 0;
    /// It started; else it ended.
    bool began = false;
};

/// Decides which aircraft the camera goes to from who is transmitting (ADR 0023). Single-threaded, and never
/// reads the clock.
class Voices {
  public:
    using Clock = ownership::Clock;

    /// An aircraft started or ended a transmission. One heard on two frequencies at once is one
    /// transmission, until it ends on both.
    void heard(const Transmission& t, Clock::time_point now);

    /// Forgets every transmission so far, also those still going on.
    void forget() { calls_.clear(); }

    /// The shortest time from one move to the next, from `kShortestVoiceStaySeconds` to
    /// `kLongestVoiceStaySeconds`. It counts for the aircraft the camera is on too.
    void setStay(double seconds) { staySeconds_ = seconds; }
    double staySeconds() const { return staySeconds_; }

    /// The aircraft to go to now from `following`, among those `canSee` allows: one transmitting before one
    /// that has just finished, and the latest first. Nothing while the camera is to stay: while the aircraft
    /// it follows is transmitting, and for `staySeconds` after the last move.
    std::optional<rig::Callsign> next(const std::optional<rig::Callsign>& following,
                                      const std::function<bool(const rig::Callsign&)>& canSee,
                                      Clock::time_point now);

  private:
    struct Call {
        rig::Callsign callsign;
        Clock::time_point beganAt;
        // The frequencies it is still heard on.
        std::set<std::int64_t> on;
        // When it ended on the last of them.
        Clock::time_point endedAt{};

        bool talking() const { return !on.empty(); }
    };

    std::vector<Call> calls_;
    double staySeconds_ = kVoiceStaySeconds;
    std::optional<Clock::time_point> movedAt_;
};

}  // namespace spyglass::session
