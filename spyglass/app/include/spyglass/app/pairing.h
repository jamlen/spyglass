#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace spyglass::app {

/// Which phones and tablets Spyglass knows, and the code that adds one (ADR 0024 rules 3 and 4).
class Pairing {
  public:
    using Clock = std::chrono::steady_clock;
    /// Gives 32 random bits, which nobody can guess.
    using Random = std::function<std::uint32_t()>;

    static constexpr auto kCodeLasts = std::chrono::minutes(10);
    static constexpr int kMostTries = 5;
    /// The most devices known. One more makes it forget the oldest.
    static constexpr std::size_t kMostDevices = 20;

    explicit Pairing(Random random) : random_(std::move(random)) {}

    /// Makes a new code, in place of any other.
    void newCode(Clock::time_point now);
    void dropCode() { code_.reset(); }
    /// The code, while it works.
    std::optional<std::string> code(Clock::time_point now) const;

    /// Why a device wasn't paired, for its user.
    struct Refused {
        std::string why;
    };
    /// Pairs a device that sent `code`, and gives its key.
    std::variant<std::string, Refused> pair(const std::string& code, Clock::time_point now);

    /// Whether a device paired before has this key.
    bool knows(const std::string& key) const;
    std::size_t devices() const { return hashes_.size(); }
    void forget() { hashes_.clear(); }

    /// The keys' hashes, to keep between runs, with a space before each.
    std::string kept() const;
    /// Takes them from the run before, leaving out what isn't one.
    void restore(const std::string& kept);

  private:
    struct Code {
        std::string digits;
        Clock::time_point until;
        int triesLeft = kMostTries;
    };

    Random random_;
    std::optional<Code> code_;
    std::vector<std::string> hashes_;  // the oldest first
};

}  // namespace spyglass::app
