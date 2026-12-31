#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace spyglass::app {

/// How phones and tablets can reach Spyglass now (ADR 0024).
struct PhoneStatus {
    bool on = false;
    /// What to open on one, such as `http://192.168.1.20:52706`; nothing if this PC is on no home network.
    std::optional<std::string> address;
    /// The six digits that pair one, while they work.
    std::optional<std::string> code;
    int connected = 0;
    int paired = 0;
    /// Why Spyglass can't listen, for the user.
    std::optional<std::string> failure;
};

/// What the controller asks of whatever serves phones and tablets.
class Phones {
  public:
    using Clock = std::chrono::steady_clock;

    virtual ~Phones() = default;
    virtual PhoneStatus status(Clock::time_point now) = 0;
    virtual void turn(bool on) = 0;
    /// Makes a new code, in place of any other.
    virtual void newCode(Clock::time_point now) = 0;
    /// Has every device pair again.
    virtual void forget() = 0;
};

}  // namespace spyglass::app
