#pragma once

#include <atomic>
#include <chrono>
#include <optional>

namespace spyglass::app {

/// How long the camera's loop left the sim waiting, at worst. One thread runs the loop and another may ask.
class LoopGaps {
  public:
    using Clock = std::chrono::steady_clock;

    /// The loop started a round. Only for the loop's thread.
    void round(Clock::time_point now) {
        if (last_) {
            const auto gap = (now - *last_).count();
            auto longest = longest_.load();
            while (gap > longest && !longest_.compare_exchange_weak(longest, gap)) {
            }
        }
        last_ = now;
    }

    /// The longest time between two rounds since the last call, zero if there were none.
    Clock::duration take() { return Clock::duration(longest_.exchange(0)); }

  private:
    std::optional<Clock::time_point> last_;
    std::atomic<Clock::duration::rep> longest_{0};
};

}  // namespace spyglass::app
