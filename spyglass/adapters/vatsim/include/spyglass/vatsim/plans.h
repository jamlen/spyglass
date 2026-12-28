#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

/// Flight plans from VATSIM's public data, for the label when EuroScope has none (ADR 0015): portable, and
/// tested on the host. `Download` fetches the data.
namespace spyglass::vatsim {

using Clock = std::chrono::steady_clock;

/// How old the data may be when another aircraft is looked up in it.
inline constexpr std::chrono::seconds kFreshFor{60};
/// How long to wait before downloading it again, for an aircraft not in it or after a failure.
inline constexpr std::chrono::seconds kRetryAfter{60};

/// How old the data may be for the aircraft near the camera, some of which are in no data at all.
inline constexpr std::chrono::minutes kFreshForNear{5};

/// What a pilot filed, as ICAO codes; empty where they filed something else.
struct Plan {
    std::string origin, destination, aircraftType;
    /// What they are called on the radio, from the remarks; empty when these don't say.
    std::string radioCallsign{};
    /// The ICAO designator of the airline operating the flight (`OPR/BAW`), when the remarks give one.
    std::string operatorCode{};
    /// The wake turbulence category, one of `L`, `M`, `H` and `J`.
    std::string wake{};

    bool operator==(const Plan&) const = default;
};

/// The radio callsign in a flight plan's `remarks`, in capitals: `HOLIDAY` from `CALLSIGN/HOLIDAY WEB/...`.
/// Pilots also write it after `CS` or `RTF`, and with `=`, a space or other marks between. Empty when there
/// is none.
std::string radioCallsign(std::string_view remarks);

/// The operator in a flight plan's `remarks`, if it is given as three letters: `BAW` from `OPR/BAW`. Empty
/// otherwise, as pilots also write names and websites there.
std::string operatorCode(std::string_view remarks);

/// The wake turbulence category in a flight plan's `aircraft`, in ICAO's form: `M` from
/// `B738/M-SDE2E3FGIRWY/LB1`. Empty when it is in another.
std::string wakeCategory(std::string_view aircraft);

/// Every online pilot's plan by callsign.
using Plans = std::map<std::string, Plan, std::less<>>;

/// Why the data couldn't be had.
struct Failure {
    std::string detail;
};

/// The plans in VATSIM's data feed (version 3), or why it can't be read. A pilot without a plan is left out.
std::variant<Plans, Failure> parsePlans(std::string_view json);

/// Not known yet: the data is being downloaded.
struct Looking {};
/// The data has no plan for the aircraft.
struct NoPlan {};

/// What is known of one aircraft's plan.
using Answer = std::variant<Looking, NoPlan, Failure, Plan>;

/// Decides when the data is downloaded, and answers from it. Only when a plan is wanted, never more often
/// than every `kRetryAfter`, and not again for an aircraft whose plan was found.
class Lookup {
  public:
    /// What is known of `callsign`'s plan.
    Answer answer(std::string_view callsign, Clock::time_point now);

    /// `callsign`'s plan in the data there is, however old; null when it has none.
    const Plan* find(std::string_view callsign) const;

    /// Asks for data no older than `kFreshForNear`, for `find`.
    void wantNear(Clock::time_point now);

    /// Whether to start a download now, for the `answer` or `wantNear` since the last call. Then call
    /// `downloaded` with what came.
    bool due(Clock::time_point now);

    /// The body of the feed, or why there is none.
    void downloaded(std::variant<std::string, Failure> body, Clock::time_point now);

  private:
    Plans plans_;
    std::optional<Failure> failure_;
    std::optional<Clock::time_point> startedAt_, gotAt_;
    bool downloading_ = false;
    bool wanted_ = false;
    bool nearWanted_ = false;
    std::string askedFor_;
    Clock::time_point askedAt_{};
    // The last aircraft found, kept when the data is out of date.
    std::string foundFor_;
    Plan found_;
};

}  // namespace spyglass::vatsim
