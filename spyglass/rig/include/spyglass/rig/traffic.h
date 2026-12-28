#pragma once

#include <optional>
#include <string>

#include "spyglass/rig/callsign.h"
#include "spyglass/rig/geo.h"

namespace spyglass::rig {

/// What the sim says of an aircraft's type and size; either may be unknown.
struct Airframe {
    /// The ICAO type designator, such as "A388".
    std::optional<std::string> type;
    /// The wingspan in metres.
    std::optional<double> spanM;

    bool operator==(const Airframe&) const = default;
};

/// Port: where the sim's aircraft are. Each sim's adapter implements it.
class Traffic {
  public:
    virtual ~Traffic() = default;

    /// Where the aircraft with `callsign` is now, or nothing if the sim has no such aircraft.
    virtual std::optional<GeoPoint> position(const Callsign& callsign) = 0;

    /// The type and size of the aircraft with `callsign`, as far as the sim knows them.
    virtual Airframe airframe(const Callsign& callsign) = 0;
};

}  // namespace spyglass::rig
