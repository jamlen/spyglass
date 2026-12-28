#pragma once

namespace spyglass::rig {

/// A position: latitude and longitude in degrees on WGS-84, and altitude in metres as the sims
/// report it, above mean sea level. The rig treats that altitude as height above the WGS-84
/// ellipsoid. The two differ by the geoid's height, tens of metres, but the camera and the target
/// share it, and it barely changes over the few kilometres between them.
struct GeoPoint {
    double latDeg;
    double lonDeg;
    double altM;
};

/// Metres east, north and up from the camera: the frame the rig aims in.
struct Enu {
    double eastM;
    double northM;
    double upM;
};

/// Where the camera looks: heading in degrees clockwise from true north, and pitch in degrees,
/// positive up.
struct Aim {
    double headingDeg;
    double pitchDeg;
};

/// The aim that looks from the camera at `target`. Its heading is at least 0 and under 360.
Aim aimAt(Enu target);

/// `point` in the east-north-up frame at `camera`.
Enu toEnu(GeoPoint camera, GeoPoint point);

/// The inverse of `toEnu`: the position `offset` metres from `camera`.
GeoPoint fromEnu(GeoPoint camera, Enu offset);

/// How fast an aircraft moves, in metres a second, once it has gone from `from` to `to` in `seconds`:
/// `before` smoothed towards that, as positions come unevenly. None after a gap, or a jump no aircraft could
/// make.
Enu velocityAfter(Enu before, GeoPoint from, GeoPoint to, double seconds);

/// Where `point` is after `seconds` at `velocity`.
GeoPoint movedOn(GeoPoint point, Enu velocity, double seconds);

/// `point` moved `forwardM` along `headingDeg` (clockwise from true north) and `upM` up.
GeoPoint shifted(GeoPoint point, double headingDeg, double forwardM, double upM);

}  // namespace spyglass::rig
