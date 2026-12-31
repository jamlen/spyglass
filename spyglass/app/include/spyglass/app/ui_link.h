#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/protocol/messages.h"

namespace spyglass::app {

/// The two queues between the camera's loop and Spyglass's window, each on a thread of its own (ADR 0021
/// rule 6). Neither ever waits for the other's work, so a slow page can't delay a frame.
class UiLink {
  public:
    using WallClock = std::chrono::system_clock;

    /// The most lines of the log kept for a page that loads.
    static constexpr std::size_t kMostLines = 500;

    /// `news` is called on the loop's thread when there is something for the window to `take`.
    explicit UiLink(std::function<void()> news) : news_(std::move(news)) {}

    /// For the loop: the terminal showed `line`.
    void say(const std::string& line, WallClock::time_point at);
    /// For the loop: a newer state, which replaces one not taken yet.
    void send(const protocol::UiState& state);
    /// For the loop: the requests since the last call, as the page sent them.
    std::vector<std::string> requests();
    /// For the loop: whether the window shows a page that has loaded.
    bool shown();

    /// For the window's thread: a message from the page. `ready`, once it has loaded, has it told
    /// everything again.
    void received(std::string message);
    /// For the window's thread: the messages for the page now, none while it isn't `shown`.
    std::vector<std::string> take(bool shown);

  private:
    std::function<void()> news_;
    std::mutex mutex_;
    std::deque<protocol::UiLogLine> lines_;
    // How many of the last `lines_` the page hasn't had.
    std::size_t unsent_ = 0;
    // The page has loaded, and has had the log from the start.
    bool ready_ = false, logged_ = false;
    bool shown_ = false;
    std::string state_;
    bool stateNew_ = false;
    std::vector<std::string> requests_;
};

}  // namespace spyglass::app
