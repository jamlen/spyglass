#pragma once

#include <array>
#include <chrono>
#include <cstddef>

#include "spyglass/protocol/messages.h"

/// The look and zoom keys both sims count while the camera is held (ADR 0012).
namespace spyglass::sim {

/// A key the sims count.
enum class Key { LookLeft, LookRight, LookUp, LookDown, ZoomIn, ZoomOut };

/// How often a held key counts again (ADR 0012 rule 3).
inline constexpr std::chrono::milliseconds kKeyRepeat{150};

/// Counts presses of each key: one when it goes down, then one every `kKeyRepeat` while it is held.
class KeyCounter {
  public:
    /// `key` is down: just pressed, or still held. A sim that sends no key-up repeats this.
    void down(Key key, std::chrono::steady_clock::time_point now);

    /// `key` was let go.
    void up(Key key);

    /// Every press counted so far.
    const protocol::Keys& counts() const { return counts_; }

  private:
    struct Held {
        bool down = false;
        std::chrono::steady_clock::time_point counted{};
    };

    std::array<Held, 6> held_{};
    protocol::Keys counts_{};
};

}  // namespace spyglass::sim
