#include "spyglass/rig/geo.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace spyglass::rig {

namespace {

// WGS-84, the datum both sims report latitude and longitude on.
constexpr double kA = 6378137.0;
constexpr double kF = 1.0 / 298.257223563;
constexpr double kE2 = kF * (2.0 - kF);

constexpr double kRadPerDeg = std::numbers::pi / 180.0;

struct Ecef {
    double x, y, z;
};

Ecef toEcef(GeoPoint p) {
    const double lat = p.latDeg * kRadPerDeg;
    const double lon = p.lonDeg * kRadPerDeg;
    const double n = kA / std::sqrt(1.0 - kE2 * std::sin(lat) * std::sin(lat));
    return {(n + p.altM) * std::cos(lat) * std::cos(lon), (n + p.altM) * std::cos(lat) * std::sin(lon),
            (n * (1.0 - kE2) + p.altM) * std::sin(lat)};
}

// Bowring's closed form is under a millimetre out for points near the surface, which is all the rig
// handles; an iterative solution would buy nothing here.
GeoPoint fromEcef(Ecef e) {
    const double b = kA * (1.0 - kF);
    const double ep2 = (kA * kA - b * b) / (b * b);
    const double p = std::hypot(e.x, e.y);
    const double theta = std::atan2(e.z * kA, p * b);
    const double lat =
        std::atan2(e.z + ep2 * b * std::pow(std::sin(theta), 3), p - kE2 * kA * std::pow(std::cos(theta), 3));
    const double lon = std::atan2(e.y, e.x);
    const double n = kA / std::sqrt(1.0 - kE2 * std::sin(lat) * std::sin(lat));
    return {lat / kRadPerDeg, lon / kRadPerDeg, p / std::cos(lat) - n};
}

}  // namespace

Aim aimAt(Enu target) {
    const double heading = std::atan2(target.eastM, target.northM) / kRadPerDeg;
    const double pitch = std::atan2(target.upM, std::hypot(target.eastM, target.northM)) / kRadPerDeg;
    // A heading a hair west of north comes out of atan2 as a tiny negative, which rounds to 360.
    const double wrapped = heading < 0 ? heading + 360.0 : heading;
    return {wrapped >= 360.0 ? 0.0 : wrapped, pitch};
}

Enu toEnu(GeoPoint camera, GeoPoint point) {
    const Ecef c = toEcef(camera);
    const Ecef q = toEcef(point);
    const double dx = q.x - c.x, dy = q.y - c.y, dz = q.z - c.z;
    const double lat = camera.latDeg * kRadPerDeg, lon = camera.lonDeg * kRadPerDeg;
    const double sLat = std::sin(lat), cLat = std::cos(lat), sLon = std::sin(lon), cLon = std::cos(lon);
    return {-sLon * dx + cLon * dy, -sLat * cLon * dx - sLat * sLon * dy + cLat * dz,
            cLat * cLon * dx + cLat * sLon * dy + sLat * dz};
}

GeoPoint fromEnu(GeoPoint camera, Enu offset) {
    const Ecef c = toEcef(camera);
    const double lat = camera.latDeg * kRadPerDeg, lon = camera.lonDeg * kRadPerDeg;
    const double sLat = std::sin(lat), cLat = std::cos(lat), sLon = std::sin(lon), cLon = std::cos(lon);
    const double e = offset.eastM, n = offset.northM, u = offset.upM;
    return fromEcef({c.x - sLon * e - sLat * cLon * n + cLat * cLon * u,
                     c.y + cLon * e - sLat * sLon * n + cLat * sLon * u, c.z + cLat * n + sLat * u});
}

GeoPoint shifted(GeoPoint point, double headingDeg, double forwardM, double upM) {
    const double heading = headingDeg * std::numbers::pi / 180;
    return fromEnu(point, {forwardM * std::sin(heading), forwardM * std::cos(heading), upM});
}

Enu velocityAfter(Enu before, GeoPoint from, GeoPoint to, double seconds) {
    // How quickly it follows the last positions.
    constexpr double kSmoothSeconds = 0.15;
    constexpr double kMostGapSeconds = 0.5;
    // Faster than any airliner: it was put somewhere else, or not heard of for a while.
    constexpr double kMostMps = 500;
    if (seconds <= 0) return before;
    const Enu went = toEnu(from, to);
    // Also false for a number that isn't finite.
    if (!(seconds < kMostGapSeconds && std::hypot(went.eastM, went.northM, went.upM) / seconds < kMostMps))
        return {};
    const double share = std::min(1.0, seconds / kSmoothSeconds);
    const auto towards = [&](double was, double metres) { return was + (metres / seconds - was) * share; };
    return {towards(before.eastM, went.eastM), towards(before.northM, went.northM),
            towards(before.upM, went.upM)};
}

GeoPoint movedOn(GeoPoint point, Enu velocity, double seconds) {
    return fromEnu(point, {velocity.eastM * seconds, velocity.northM * seconds, velocity.upM * seconds});
}

}  // namespace spyglass::rig
