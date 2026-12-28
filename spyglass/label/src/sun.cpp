#include "spyglass/label/sun.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace spyglass::label {

// The Astronomical Almanac's low-precision formulas for the sun.
double sunElevationDeg(double latDeg, double lonDeg, Utc utc) {
    using namespace std::chrono;
    constexpr double kRad = std::numbers::pi / 180;
    const auto j2000 = sys_days{year{2000} / January / 1} + 12h;
    const double days = duration<double, days::period>(utc - j2000).count();
    const double meanLongitude = 280.460 + 0.9856474 * days;
    const double anomaly = (357.528 + 0.9856003 * days) * kRad;
    const double longitude =
        (meanLongitude + 1.915 * std::sin(anomaly) + 0.020 * std::sin(2 * anomaly)) * kRad;
    const double tilt = (23.439 - 0.0000004 * days) * kRad;
    const double rightAscension = std::atan2(std::cos(tilt) * std::sin(longitude), std::cos(longitude));
    const double declination = std::asin(std::sin(tilt) * std::sin(longitude));
    const double sidereal = std::fmod(280.46062 + 360.98564737 * days + lonDeg, 360.0) * kRad;
    const double hourAngle = sidereal - rightAscension;
    const double lat = latDeg * kRad;
    const double up =
        std::sin(lat) * std::sin(declination) + std::cos(lat) * std::cos(declination) * std::cos(hourAngle);
    return std::asin(std::clamp(up, -1.0, 1.0)) / kRad;
}

bool isNight(double latDeg, double lonDeg, Utc utc) {
    return sunElevationDeg(latDeg, lonDeg, utc) < kNightSunDeg;
}

}  // namespace spyglass::label
