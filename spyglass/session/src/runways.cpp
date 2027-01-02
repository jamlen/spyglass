#include "spyglass/session/runways.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>

namespace spyglass::session {

namespace {

// The ends are those of the paved runway; aircraft land `past` metres further on.
struct Runway {
    std::string_view icao, name1, name2;
    double lat1, lon1, lat2, lon2;
    double past1M, past2M;
    double elevationM;
};

// Sorted by ICAO code.
constexpr Runway kRunways[] = {
#include "runways.inc"
};

constexpr double kThresholdM = 300;
constexpr double kApproachM = 5000;
// How far to the side still counts as at the runway: on the ground, and as high as a tower.
constexpr double kBesideM = 500;
constexpr double kBesideHighM = 200;
// Above the airport. Lower is a spotter's place or a roof.
constexpr double kTowerLowestM = 20;
constexpr double kTowerHighestM = 150;
constexpr double kTowerAwayM = 2500;

struct Place {
    std::string name;
    /// From the runway itself.
    double distanceM;
    double asideM;
    double heightM;
};

Place placeBy(const Runway& r, rig::GeoPoint camera) {
    const rig::Enu from = rig::toEnu(camera, {r.lat1, r.lon1, camera.altM});
    const rig::Enu to = rig::toEnu(camera, {r.lat2, r.lon2, camera.altM});
    const double east = to.eastM - from.eastM;
    const double north = to.northM - from.northM;
    const double length = std::hypot(east, north);
    // The camera's place along the runway from its first end, and to the side.
    const double along = -(from.eastM * east + from.northM * north) / length;
    const double aside = std::abs(from.eastM * north - from.northM * east) / length;
    const double beyond = std::max({-along, along - length, 0.0});

    const double toThreshold1 = std::abs(along - r.past1M);
    const double toThreshold2 = std::abs(along - (length - r.past2M));
    const std::string_view end = toThreshold1 < toThreshold2 ? r.name1 : r.name2;
    const char* what = "-runway";
    if (std::min(toThreshold1, toThreshold2) <= kThresholdM)
        what = "-threshold";
    else if (beyond > 0)
        what = "-approach";
    return {std::string(end) + what, std::hypot(beyond, aside), aside, camera.altM - r.elevationM};
}

}  // namespace

std::optional<ViewName> placeName(const Icao& icao, rig::GeoPoint camera) {
    std::optional<Place> at;
    double nearest = std::numeric_limits<double>::infinity();
    double heightM = 0;
    for (const Runway& r : std::ranges::equal_range(kRunways, icao.value(), {}, &Runway::icao)) {
        Place place = placeBy(r, camera);
        if (place.distanceM < nearest) {
            nearest = place.distanceM;
            heightM = place.heightM;
        }
        const double besideM = place.heightM < kTowerLowestM ? kBesideM : kBesideHighM;
        if (place.asideM > besideM || place.distanceM > kApproachM) continue;
        if (!at || place.distanceM < at->distanceM) at = std::move(place);
    }
    if (at) return ViewName::parse(at->name);
    if (nearest <= kTowerAwayM && heightM >= kTowerLowestM && heightM <= kTowerHighestM)
        return ViewName::parse("tower");
    return std::nullopt;
}

}  // namespace spyglass::session
