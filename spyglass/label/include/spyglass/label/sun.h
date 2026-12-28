#pragma once

#include <chrono>

/// Whether it is dark, for the label's night look (ADR 0015).
namespace spyglass::label {

/// The time in the sim, UTC.
using Utc = std::chrono::sys_time<std::chrono::seconds>;

/// It is night with the sun this far below the horizon, in degrees: about 25 minutes after sunset at
/// London's latitude, when the picture is getting dark.
inline constexpr double kNightSunDeg = -4;

/// How high the sun is over the horizon at `utc`, in degrees, to about half a degree.
double sunElevationDeg(double latDeg, double lonDeg, Utc utc);

/// Whether it is night there.
bool isNight(double latDeg, double lonDeg, Utc utc);

}  // namespace spyglass::label
