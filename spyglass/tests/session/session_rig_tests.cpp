#include <doctest/doctest.h>

#include "../support/fake_traffic.h"
#include "spyglass/rig/rig.h"
#include "spyglass/session/session.h"

using namespace spyglass;

namespace {

const rig::GeoPoint kTower{51.154355, -0.183988, 106.1};

// One frame as the app runs it: the rig steps with the session's intent, and its range goes back
// to the session for the target it stepped with.
rig::Shot frame(session::Session& s, rig::Rig& r, session::ownership::Clock::time_point now) {
    const rig::Intent intent = *s.intent();
    const rig::Shot shot = r.step(intent, now);
    if (intent.target && shot.rangeM) s.targetRange(*intent.target, *shot.rangeM, now);
    return shot;
}

const session::ownership::Clock::time_point kT0 =
    session::ownership::Clock::time_point{} + std::chrono::hours(1);

}  // namespace

TEST_CASE("a target flying out of range sends the camera back to its resting aim") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {9000, 0, 0});
    rig::Rig r(traffic);
    session::Session s(*session::View::make(kTower, {269, -5}, 1), session::Range::standard());
    s.select(session::Source::EuroScope, *rig::Callsign::parse("EZY41PR"));
    frame(s, r, kT0);
    traffic.place("EZY41PR", kTower, {10000, 0, 0});
    frame(s, r, kT0 + session::kRangeTrendWindow);
    // A frame after a gap cuts to the aim wanted, rather than gliding there (issue #40).
    CHECK(frame(s, r, kT0 + session::kRangeTrendWindow + rig::kZoomEaseGap + std::chrono::milliseconds(1))
              .aim.headingDeg == doctest::Approx(269));
}
