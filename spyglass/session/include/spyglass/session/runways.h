#pragma once

#include <optional>

#include "spyglass/rig/geo.h"
#include "spyglass/session/saved_views.h"

/// Names for views from where the camera is at an airport.
namespace spyglass::session {

/// What to call a view from `camera` at `icao`: `27l-threshold` by where aircraft land on that runway,
/// `27l-runway` beside that half of it, `27l-approach` under the way in to it, or `tower` high up at the
/// airport away from all of those. Nothing elsewhere, or if the airport's runways aren't known.
std::optional<ViewName> placeName(const Icao& icao, rig::GeoPoint camera);

}  // namespace spyglass::session
