#pragma once

#include <string>
#include <string_view>
#include <variant>

#include "spyglass/session/voices.h"

namespace spyglass::trackaudio {

/// A message about something else, such as a frequency, or a transmission of a controller's or an ATIS's.
struct Ignored {};

/// A message about a transmission that doesn't say what it should.
struct Bad {
    /// What is wrong, for the log.
    std::string detail;
};

/// What TrackAudio's message `text` says of an aircraft's transmission: `kRxBegin` and `kRxEnd`, with a
/// `callsign` and a `pFrequencyHz` in `value`.
std::variant<session::Transmission, Ignored, Bad> parse(std::string_view text);

}  // namespace spyglass::trackaudio
