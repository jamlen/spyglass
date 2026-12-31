#pragma once

#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

namespace spyglass::app {

/// Turns Spyglass's window on and off: the camera's loop says, on its thread, and the main thread, which the
/// window needs, waits to be told (ADR 0021 rules 6 and 9).
class WindowSwitch {
  public:
    /// For the loop, on each round: whether the window is to be open. True if that changed, for the window
    /// to be told.
    bool want(bool on) {
        {
            const std::lock_guard lock(mutex_);
            if (asked_ == on) return false;
            atStart_ = !asked_;
            asked_ = on_ = on;
        }
        changed_.notify_all();
        return true;
    }
    /// For the loop: it has ended, so no window is wanted again.
    void finish() {
        {
            const std::lock_guard lock(mutex_);
            finished_ = true;
        }
        changed_.notify_all();
    }
    /// For the loop: why the window failed, once.
    std::optional<std::string> failure() {
        const std::lock_guard lock(mutex_);
        return std::exchange(failure_, std::nullopt);
    }

    /// For the main thread: waits until the window is to open. False once the loop has ended.
    bool wait() {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [&] { return on_ || finished_; });
        return !finished_;
    }
    /// For the main thread: whether the window is to stay open.
    bool wanted() {
        const std::lock_guard lock(mutex_);
        return on_ && !finished_;
    }
    /// For the main thread: whether the window was wanted from the loop's start, not turned on since.
    bool atStart() {
        const std::lock_guard lock(mutex_);
        return atStart_;
    }
    /// For the main thread: the window failed. It stays closed until the loop has wanted it off, then on.
    void failed(std::string why) {
        const std::lock_guard lock(mutex_);
        on_ = false;
        failure_ = std::move(why);
    }

  private:
    std::mutex mutex_;
    std::condition_variable changed_;
    // What the loop last said, and what holds now.
    std::optional<bool> asked_;
    bool on_ = false, atStart_ = false, finished_ = false;
    std::optional<std::string> failure_;
};

}  // namespace spyglass::app
