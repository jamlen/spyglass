#pragma once

#include <chrono>

#include "spyglass/label/label.h"

/// How a label moves between the places it is given, as the sims say where the aircraft are only 10 to 20
/// times a second.
namespace spyglass::label {

/// The shortest and longest a glide takes: about as often as the sims report.
inline constexpr std::chrono::milliseconds kLeastGlide{45}, kMostGlide{120};

/// Works out how long a glide is to take: until the next place is due, so that a label neither stops on the
/// way nor falls behind.
class Pace {
  public:
    using Clock = std::chrono::steady_clock;

    /// New places came at `now`. Returns how long to glide to them.
    Clock::duration heard(Clock::time_point now);

  private:
    Clock::time_point heardAt_{};
    Clock::duration glide_ = kLeastGlide;
};

/// One label's way to its place.
class Glide {
  public:
    using Clock = std::chrono::steady_clock;

    /// Goes to `to` from where it is at `now`, evenly over `takes`. The place it is already going to changes
    /// nothing.
    void go(Pixels to, Clock::time_point now, Clock::duration takes);

    /// Is at `to` at once.
    void jump(Pixels to);

    /// Where it is at `now`.
    Pixels at(Clock::time_point now) const;

  private:
    struct Point {
        double x = 0, y = 0;
    };
    Point pointAt(Clock::time_point now) const;

    Point from_;
    Pixels to_;
    Clock::time_point leftAt_{};
    Clock::duration takes_{};
};

}  // namespace spyglass::label
