#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "spyglass/protocol/messages.h"
#include "spyglass/rig/geo.h"
#include "spyglass/rig/rig.h"

/// What either sim tells the app's controller: the X-Plane plugin over the link (ADR 0011), MSFS from
/// the in-process SimConnect core (ADR 0008 rule 4).
namespace spyglass::sim {

/// The sims Spyglass drives.
enum class Sim { Msfs, XPlane };

/// The camera as the sim last reported it.
enum class Camera {
    /// Not held by Spyglass.
    NotAcquired,
    /// Held by Spyglass.
    Acquired,
    /// Held by another add-on (MSFS).
    AcquiredByOther,
    /// Add-on cameras are switched off in the sim (MSFS).
    UserDisabled,
    /// The user picked another view, which took the camera back (X-Plane).
    ViewChanged,
};

/// An aircraft near the camera, other than the one followed, for `labels all` (ADR 0015).
struct Neighbour {
    std::string callsign;
    /// Its type and size, as far as the sim knows them.
    rig::Airframe airframe;
    double altM = 0;
    /// The middle of its fuselage; X-Plane's plugin doesn't report it.
    rig::GeoPoint middle{};
    /// It is fast enough to be in the air (`kFlyingMps`); X-Plane's plugin doesn't report it.
    bool flying = false;
    /// It has moved lately, so it isn't parked.
    bool active = true;
    /// Metres from the camera.
    double rangeM = 0;
    /// Where it is in the view, and the zoom it was shown at.
    rig::Nudge seenAt;
    double zoom = 1;
};

/// Where an aircraft is in its flight, as far as its height, climb and speed tell.
enum class Phase { Stand, Taxi, Departing, Approach, Flying };

/// An aircraft near the camera in any direction, to pick one to follow (ADR 0022).
struct Nearby {
    std::string callsign;
    /// Its ICAO type, if the sim gives it.
    std::optional<std::string> type;
    /// Its true heading, if known.
    std::optional<double> headingDeg;
    /// Metres from the camera.
    double rangeM = 0;
    /// Its true bearing from the camera.
    double bearingDeg = 0;
    /// Its height above mean sea level.
    double altM = 0;
    /// Nothing if its height above the ground isn't known.
    std::optional<Phase> phase;
};

/// Where the camera looks in a frame, whatever it follows, and the angle its picture is wide.
struct Gaze {
    double headingDeg = 0;
    double widthDeg = 0;
};

/// One snapshot from a sim. A newer one replaces it.
struct Report {
    /// The acquire this report is about; others are stale (ADR 0011 rule 3).
    std::int64_t acquireId = 0;
    /// The last intent the sim applied.
    std::optional<std::int64_t> appliedSeq;
    /// Whether Spyglass holds the camera.
    Camera camera = Camera::NotAcquired;
    /// Where the sim's camera is, once known.
    std::optional<protocol::View> view;
    /// Where the held camera looks. `view` is where it would with no aircraft to follow.
    std::optional<Gaze> gaze;
    /// The followed aircraft, once the sim has looked for it.
    std::optional<protocol::TargetReport> target;
    /// The other aircraft near the camera and in front of it, nearest first; none unless asked for, or
    /// while the camera moves to a new target.
    std::vector<Neighbour> neighbours;
    /// The aircraft near the camera in any direction (`Neighbours::around`); none unless asked for. Nothing
    /// from X-Plane's plugin, which reports them on their own.
    std::optional<std::vector<Nearby>> nearby;
    /// Look and zoom key presses counted while the camera was held (ADR 0012).
    protocol::Keys keys{};
    /// The time in the sim, UTC, if it says (MSFS).
    std::optional<std::chrono::sys_time<std::chrono::seconds>> time;
    /// When the sim last refused a camera update (MSFS `CAMERA_API`, ADR 0010).
    std::optional<std::chrono::steady_clock::time_point> lastRejection;
};

/// A sim's camera as the view schema allows it: heading wrapped into [0, 360), pitch held within ±90,
/// and a zoom that isn't over 0 taken as 1. Both sims report headings outside [0, 360).
protocol::View wireView(rig::GeoPoint camera, double headingDeg, double pitchDeg, double zoom);

/// The rig's target state as reported, or nothing when there is no target.
std::optional<protocol::TargetState> wireState(rig::TargetState state);

std::optional<protocol::AircraftPhase> wirePhase(std::optional<Phase> phase);

}  // namespace spyglass::sim
