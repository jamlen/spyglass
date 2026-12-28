#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace spyglass::rig {

/// An aircraft's callsign, normalised so that sources and sims compare equal (ADR 0005 rule 1).
class Callsign {
  public:
    /// `raw` with spaces and hyphens dropped and letters upper-cased. Nothing if that leaves no
    /// characters, or if `raw` has any character other than ASCII letters, digits, spaces and hyphens.
    static std::optional<Callsign> parse(std::string_view raw);

    /// The normalised callsign: one or more ASCII upper-case letters and digits.
    const std::string& value() const { return value_; }

    /// Equal when the normalised callsigns are.
    friend bool operator==(const Callsign&, const Callsign&) = default;

  private:
    explicit Callsign(std::string value) : value_(std::move(value)) {}

    std::string value_;
};

}  // namespace spyglass::rig
