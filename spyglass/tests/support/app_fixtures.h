// Controllers in common states, for the app's tests.
#pragma once

#include <chrono>
#include <string>
#include <vector>

#include "spyglass/app/controller.h"
#include "spyglass/protocol/schemas.h"

namespace spyglass::testing {

using namespace std::chrono_literals;
using Lines = std::vector<std::string>;

inline const app::Clock::time_point kT0 = app::Clock::time_point{} + 1h;
inline const protocol::View kTowerView{106.1, 269, 51.154355, -0.183988, -5, 2};

inline console::Command trackCmd(const char* callsign) {
    return console::Track{*rig::Callsign::parse(callsign)};
}

inline protocol::XplaneState report(protocol::CameraHold camera, std::int64_t acquireId,
                                    std::optional<std::int64_t> applied,
                                    std::optional<protocol::TargetReport> target = std::nullopt,
                                    protocol::Keys keys = {}) {
    return {.acquireId = acquireId,
            .appliedSeq = applied,
            .camera = camera,
            .keys = keys,
            .seq = 0,
            .target = std::move(target),
            .type = protocol::XplaneStateType::XPLANE_STATE,
            .v = 1,
            .view = kTowerView};
}

inline protocol::TargetReport target(const char* callsign, protocol::TargetState state,
                                     std::optional<double> rangeM = std::nullopt,
                                     std::optional<double> spanM = std::nullopt,
                                     std::optional<std::string> type = std::nullopt,
                                     std::optional<double> zoom = std::nullopt) {
    // In the middle of the view.
    return {.aircraftType = std::move(type),
            .callsign = callsign,
            .rangeM = rangeM,
            .rightShare = 0,
            .spanM = spanM,
            .state = state,
            .upShare = 0,
            .zoom = zoom};
}

inline std::int64_t sentSeq(app::Controller& c, app::Clock::time_point now) { return c.outgoing(now)->seq; }

// A controller connected to the plugin, without the camera.
inline app::Controller connected() {
    app::Controller c(session::Range::standard());
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0);
    return c;
}

// A controller holding the camera at the tower view.
/// The aircraft near the camera, as X-Plane's plugin sends them.
inline protocol::XplaneNearby nearbyAre(std::vector<protocol::NearbyAircraft> aircraft) {
    return {.aircraft = std::move(aircraft),
            .type = protocol::XplaneNearbyType::XPLANE_NEARBY,
            .v = protocol::schema::kLinkVersion};
}

inline app::Controller holding() {
    app::Controller c = connected();
    c.command(console::Acquire{}, kT0);
    const auto seq = sentSeq(c, kT0);
    c.received(report(protocol::CameraHold::HELD, 1, seq), kT0);
    return c;
}

// A controller holding the camera and following EZY41PR at 2.3 km.
inline app::Controller following(const char* callsign = "EZY41PR") {
    app::Controller c = holding();
    c.command(trackCmd(callsign), kT0);
    const auto seq = sentSeq(c, kT0);
    c.received(
        report(protocol::CameraHold::HELD, 1, seq, target(callsign, protocol::TargetState::TRACKING, 2300)),
        kT0);
    return c;
}

}  // namespace spyglass::testing
