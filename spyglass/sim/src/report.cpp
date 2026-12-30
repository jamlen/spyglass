#include "spyglass/sim/report.h"

#include <algorithm>
#include <cmath>

namespace spyglass::sim {

protocol::View wireView(rig::GeoPoint camera, double headingDeg, double pitchDeg, double zoom) {
    double heading = std::fmod(headingDeg, 360.0);
    if (heading < 0) heading += 360.0;
    if (!(heading < 360.0)) heading = 0;  // -1e-15 wraps to 360, and NaN
    const double pitch = std::isfinite(pitchDeg) ? std::clamp(pitchDeg, -90.0, 90.0) : 0;
    return {camera.altM,   heading, camera.latDeg,
            camera.lonDeg, pitch,   zoom > 0 && std::isfinite(zoom) ? zoom : 1};
}

std::optional<protocol::TargetState> wireState(rig::TargetState state) {
    switch (state) {
        case rig::TargetState::Tracking:
            return protocol::TargetState::TRACKING;
        case rig::TargetState::NotFound:
            return protocol::TargetState::NOT_FOUND;
        case rig::TargetState::BadPosition:
            return protocol::TargetState::BAD_POSITION;
        case rig::TargetState::None:
            return std::nullopt;
    }
    return std::nullopt;
}

std::optional<protocol::AircraftPhase> wirePhase(std::optional<Phase> phase) {
    if (!phase) return std::nullopt;
    switch (*phase) {
        case Phase::Stand:
            return protocol::AircraftPhase::STAND;
        case Phase::Taxi:
            return protocol::AircraftPhase::TAXI;
        case Phase::Departing:
            return protocol::AircraftPhase::DEPARTING;
        case Phase::Approach:
            return protocol::AircraftPhase::APPROACH;
        case Phase::Flying:
            return protocol::AircraftPhase::FLYING;
    }
    return std::nullopt;
}

}  // namespace spyglass::sim
