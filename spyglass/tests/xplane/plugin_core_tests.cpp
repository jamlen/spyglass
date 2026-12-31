// The X-Plane plugin's logic (ADR 0008 rule 5, ADR 0011).
#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <numbers>

#include "../support/fake_traffic.h"
#include "spyglass/link/link.h"
#include "spyglass/xplane/plugin_core.h"

using namespace spyglass;
using namespace std::chrono_literals;
using xplane::CameraCall;
using xplane::Clock;
using xplane::PluginCore;

namespace {

const Clock::time_point kT0 = Clock::time_point{} + 1h;
const protocol::View kXplaneView{80, 90, 51.47, -0.45, 0, 1};
const protocol::View kTower{106.1, 269, 51.154355, -0.183988, -5, 2};

protocol::Intent intent(std::int64_t seq, bool hold, std::int64_t acquireId,
                        std::optional<protocol::View> view = kTower,
                        std::optional<std::string> target = std::nullopt) {
    return {.acquireId = acquireId,
            .autoZoom = std::nullopt,
            .hold = hold,
            .nudge = {},
            .seq = seq,
            .target = std::move(target),
            .type = protocol::IntentType::INTENT,
            .v = 2,
            .view = view};
}

struct Fixture {
    testing::FakeTraffic traffic;
    PluginCore core{traffic};

    Fixture() { traffic.place("EZY41PR", {51.154355, -0.183988, 106.1}, {0, 2000, 0}); }

    void hold(std::optional<std::string> target = std::nullopt) {
        core.received(intent(1, true, 1, kTower, std::move(target)), kXplaneView, kT0);
    }
};

}  // namespace

// --- Matching TCAS flight ids

TEST_CASE("a flight id names its callsign") {
    CHECK(xplane::flightIdMatches("EZY41PR", *rig::Callsign::parse("EZY41PR")));
}

TEST_CASE("a flight id is matched whatever its case and spacing") {
    CHECK(xplane::flightIdMatches("ezy 41pr", *rig::Callsign::parse("EZY41PR")));
}

TEST_CASE("a different flight id doesn't match") {
    CHECK_FALSE(xplane::flightIdMatches("EZY41PY", *rig::Callsign::parse("EZY41PR")));
}

TEST_CASE("a callsign longer than a flight id matches on its first seven characters") {
    CHECK(xplane::flightIdMatches("BAW123A", *rig::Callsign::parse("BAW123AB")));
}

TEST_CASE("an empty flight id matches nothing") {
    CHECK_FALSE(xplane::flightIdMatches("", *rig::Callsign::parse("EZY41PR")));
}

// --- Holding the camera

TEST_CASE("a hold takes the camera") {
    Fixture f;
    CHECK(f.core.received(intent(1, true, 1), kXplaneView, kT0) == CameraCall::Take);
}

TEST_CASE("a resent hold doesn't take the camera again") {
    Fixture f;
    f.hold();
    CHECK(f.core.received(intent(1, true, 1), kXplaneView, kT0) == std::nullopt);
}

TEST_CASE("no hold, no camera") {
    Fixture f;
    CHECK(f.core.received(intent(1, false, 0), kXplaneView, kT0) == std::nullopt);
}

TEST_CASE("an intent without hold releases a held camera") {
    Fixture f;
    f.hold();
    CHECK(f.core.received(intent(2, false, 1), kXplaneView, kT0) == CameraCall::Release);
}

TEST_CASE("a camera lost to a view change isn't taken again for the same acquire") {
    Fixture f;
    f.hold();
    f.core.lost();
    CHECK(f.core.received(intent(1, true, 1), kXplaneView, kT0 + 1s) == std::nullopt);
}

TEST_CASE("a new acquire takes the camera again after a loss") {
    Fixture f;
    f.hold();
    f.core.lost();
    CHECK(f.core.received(intent(2, true, 2), kXplaneView, kT0 + 1s) == CameraCall::Take);
}

TEST_CASE("a loss is reported for its acquire") {
    Fixture f;
    f.hold();
    f.core.lost();
    CHECK(f.core.report(kXplaneView).camera == protocol::CameraHold::LOST);
}

TEST_CASE("a loss is reported free once the app stops asking for the camera") {
    Fixture f;
    f.hold();
    f.core.lost();
    f.core.received(intent(2, false, 1), kXplaneView, kT0);
    CHECK(f.core.report(kXplaneView).camera == protocol::CameraHold::FREE);
}

TEST_CASE("a held camera is reported held") {
    Fixture f;
    f.hold();
    CHECK(f.core.report(kXplaneView).camera == protocol::CameraHold::HELD);
}

TEST_CASE("a released camera is reported free") {
    Fixture f;
    f.hold();
    f.core.received(intent(2, false, 1), kXplaneView, kT0);
    CHECK(f.core.report(kXplaneView).camera == protocol::CameraHold::FREE);
}

TEST_CASE("the report names the acquire it is about") {
    Fixture f;
    f.core.received(intent(1, true, 4), kXplaneView, kT0);
    CHECK(f.core.report(kXplaneView).acquireId == 4);
}

TEST_CASE("the app going quiet releases the camera") {
    Fixture f;
    f.hold();
    CHECK(f.core.tick(kT0 + xplane::kAppSilence + 1ms) == CameraCall::Release);
}

TEST_CASE("the app quiet for less than the limit keeps the camera") {
    Fixture f;
    f.hold();
    CHECK(f.core.tick(kT0 + xplane::kAppSilence) == std::nullopt);
}

TEST_CASE("a restarted app's first acquire takes the camera, however soon it restarts") {
    // Each app run starts its acquire ids from the clock (ADR 0011, consequences).
    Fixture f;
    f.hold();
    f.core.lost();
    CHECK(f.core.received(intent(1, true, 1765800000001), kXplaneView, kT0 + 1s) == CameraCall::Take);
}

TEST_CASE("an acquire id already served isn't taken again after a silence") {
    Fixture f;
    f.hold();
    f.core.lost();
    CHECK(f.core.received(intent(2, true, 1), kXplaneView, kT0 + xplane::kAppSilence + 1ms) == std::nullopt);
}

TEST_CASE("a hold resent after a long freeze is still reported held for its id") {
    Fixture f;
    f.hold();
    f.core.received(intent(2, true, 1), kXplaneView, kT0 + xplane::kAppSilence + 1ms);
    CHECK(f.core.report(kXplaneView).acquireId == 1);
}

TEST_CASE("a new acquire id while holding makes no call") {
    Fixture f;
    f.hold();
    CHECK(f.core.received(intent(2, true, 2), kXplaneView, kT0) == std::nullopt);
}

TEST_CASE("a new acquire id while holding is reported held for that id") {
    Fixture f;
    f.hold();
    f.core.received(intent(2, true, 2), kXplaneView, kT0);
    CHECK(f.core.report(kXplaneView).acquireId == 2);
}

TEST_CASE("disabling the plugin releases a held camera") {
    Fixture f;
    f.hold();
    CHECK(f.core.disable() == CameraCall::Release);
}

TEST_CASE("disabling the plugin without the camera makes no call") {
    Fixture f;
    CHECK(f.core.disable() == std::nullopt);
}

// --- Frames

TEST_CASE("a frame holds the intent's position") {
    Fixture f;
    f.hold();
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).camera.latDeg == doctest::Approx(51.154355));
}

TEST_CASE("a frame without a target looks along the view") {
    Fixture f;
    f.hold();
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).aim.headingDeg == doctest::Approx(269));
}

TEST_CASE("a frame aims at the target") {
    Fixture f;
    f.hold("EZY41PR");
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).aim.headingDeg == doctest::Approx(0).epsilon(0.001));
}

TEST_CASE("a frame with auto-zoom zooms with the target's distance") {
    Fixture f;
    protocol::Intent zoomed = intent(1, true, 1, kTower, "EZY41PR");
    zoomed.autoZoom = rig::kAutoZoomShare;
    f.core.received(zoomed, kXplaneView, kT0);
    CHECK(
        f.core.frame(kT0, rig::kViewWidthPerRange).zoom ==
        doctest::Approx(std::min((rig::kAutoZoomShare * rig::kViewWidthPerRange) * 2000 / rig::kDefaultSpanM,
                                 rig::kMaxAutoZoom))
            .epsilon(0.001));
}

TEST_CASE("a frame has the view's zoom") {
    Fixture f;
    f.hold();
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).zoom == doctest::Approx(2));
}

TEST_CASE("the report says where the camera looks, and how wide, only while it is held") {
    Fixture f;
    CHECK_FALSE(f.core.report(kXplaneView).gaze);
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    const auto gaze = f.core.report(kXplaneView).gaze.value();
    CHECK(std::remainder(gaze.headingDeg, 360) == doctest::Approx(0).epsilon(0.001));
    CHECK(gaze.widthDeg == doctest::Approx(35.5).epsilon(0.01));
    f.core.lost();
    CHECK_FALSE(f.core.report(kXplaneView).gaze);
}

TEST_CASE("a hold without a view holds X-Plane's view") {
    Fixture f;
    f.core.received(intent(1, true, 1, std::nullopt), kXplaneView, kT0);
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).camera.latDeg == doctest::Approx(51.47));
}

TEST_CASE("a hold without a view keeps X-Plane's aim") {
    Fixture f;
    f.core.received(intent(1, true, 1, std::nullopt), kXplaneView, kT0);
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).aim.headingDeg == doctest::Approx(90));
}

TEST_CASE("a later intent's view moves the held camera") {
    Fixture f;
    f.core.received(intent(1, true, 1, std::nullopt), kXplaneView, kT0);
    f.core.received(intent(2, true, 1, kTower), kXplaneView, kT0);
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).camera.latDeg == doctest::Approx(51.154355));
}

// --- Reports

TEST_CASE("the report says which intent was applied") {
    Fixture f;
    f.core.received(intent(7, false, 0), kXplaneView, kT0);
    CHECK(f.core.report(kXplaneView).appliedSeq == 7);
}

TEST_CASE("a report before any intent has applied nothing") {
    Fixture f;
    CHECK_FALSE(f.core.report(kXplaneView).appliedSeq.has_value());
}

TEST_CASE("each report has the next seq") {
    Fixture f;
    f.core.report(kXplaneView);
    CHECK(f.core.report(kXplaneView).seq == 2);
}

TEST_CASE("the report carries X-Plane's view") {
    Fixture f;
    CHECK(f.core.report(kXplaneView).view.latDeg == doctest::Approx(51.47));
}

TEST_CASE("while held, the report carries the view held, not X-Plane's zoomed camera") {
    Fixture f;
    f.hold();
    protocol::View zoomed = kXplaneView;
    zoomed.zoom = 32;
    CHECK(f.core.report(zoomed).view.zoom == kTower.zoom);
}

TEST_CASE("the report says the target is tracked, with its range") {
    Fixture f;
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    CHECK(*f.core.report(kXplaneView).target->rangeM == doctest::Approx(2000).epsilon(0.001));
}

TEST_CASE("the report says the target isn't in X-Plane") {
    Fixture f;
    f.hold("EZY41PY");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    CHECK(f.core.report(kXplaneView).target->state == protocol::TargetState::NOT_FOUND);
}

TEST_CASE("the report has no target before a frame has looked for it") {
    Fixture f;
    f.hold("EZY41PR");
    CHECK_FALSE(f.core.report(kXplaneView).target.has_value());
}

TEST_CASE("a restarted app isn't told of the target found for the one before") {
    Fixture f;
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    f.core.received(intent(2, false, 1, kTower, "EZY41PR"), kXplaneView, kT0);
    CHECK_FALSE(f.core.report(kXplaneView).target);
}

TEST_CASE("a camera taken again reports no target before a frame has looked for it") {
    Fixture f;
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    f.core.received(intent(2, false, 1, kTower, "EZY41PR"), kXplaneView, kT0);
    f.core.received(intent(3, true, 2, kTower, "EZY41PR"), kXplaneView, kT0);
    CHECK_FALSE(f.core.report(kXplaneView).target);
}

TEST_CASE("the report drops a previous target's finding") {
    Fixture f;
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    f.core.received(intent(2, true, 1, kTower, "BAW31A"), kXplaneView, kT0);
    CHECK_FALSE(f.core.report(kXplaneView).target.has_value());
}

TEST_CASE("an intent with an unparseable target is treated as none") {
    Fixture f;
    f.hold("--");
    CHECK(f.core.frame(kT0, rig::kViewWidthPerRange).aim.headingDeg == doctest::Approx(269));
}

TEST_CASE("a TCAS target's type gives its size") {
    CHECK(xplane::tcasAirframe("A388") == rig::Airframe{"A388", 79.8});
}

TEST_CASE("a TCAS target of a type not in the table has no size") {
    CHECK(xplane::tcasAirframe("ZZZZ") == rig::Airframe{"ZZZZ", std::nullopt});
}

TEST_CASE("a TCAS target with no type has no airframe") {
    CHECK(xplane::tcasAirframe("") == rig::Airframe{});
}

TEST_CASE("the aim is above a TCAS target by its share of the wingspan") {
    CHECK(xplane::aimPoint({51.47, -0.45, 25}, std::nullopt, 80).altM ==
          doctest::Approx(25 + xplane::kAimAboveSpan * 80));
}

TEST_CASE("the aim is above a TCAS target of unknown size by the default span's share") {
    CHECK(xplane::aimPoint({51.47, -0.45, 25}, std::nullopt, std::nullopt).altM ==
          doctest::Approx(25 + xplane::kAimAboveSpan * rig::kDefaultSpanM));
}

TEST_CASE("the aim is ahead of a TCAS target along its heading") {
    const rig::GeoPoint reported{51.47, -0.45, 25};
    CHECK(rig::toEnu(reported, xplane::aimPoint(reported, 180, 80)).northM ==
          doctest::Approx(-rig::kAimForwardSpan * 80));
}

TEST_CASE("the aim is straight above a TCAS target of unknown heading") {
    const rig::GeoPoint reported{51.47, -0.45, 25};
    const rig::Enu e = rig::toEnu(reported, xplane::aimPoint(reported, std::nullopt, 80));
    CHECK(std::hypot(e.eastM, e.northM) == doctest::Approx(0).epsilon(1e-6));
}

TEST_CASE("a target report carries the traffic's wingspan") {
    Fixture f;
    f.traffic.airframes["EZY41PR"] = {"A319", 34};
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    CHECK(f.core.report(kXplaneView).target->spanM == 34);
}

TEST_CASE("a target report carries the traffic's type") {
    Fixture f;
    f.traffic.airframes["EZY41PR"] = {"A319", 34};
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    CHECK(f.core.report(kXplaneView).target->aircraftType == "A319");
}

TEST_CASE("an 80 degree field of view is 1.68 times the distance across") {
    CHECK(xplane::viewWidthPerRange(80) == doctest::Approx(1.678).epsilon(0.001));
}

TEST_CASE("a field of view of 1 degree can be used") { CHECK(xplane::viewWidthPerRange(1).has_value()); }

TEST_CASE("a field of view of 170 degrees can be used") { CHECK(xplane::viewWidthPerRange(170).has_value()); }

TEST_CASE("a field of view under 1 degree can't be used") {
    CHECK_FALSE(xplane::viewWidthPerRange(0.9).has_value());
}

TEST_CASE("a field of view over 170 degrees can't be used") {
    CHECK_FALSE(xplane::viewWidthPerRange(170.1).has_value());
}

TEST_CASE("a field of view that isn't a number can't be used") {
    CHECK_FALSE(xplane::viewWidthPerRange(std::numeric_limits<double>::quiet_NaN()).has_value());
}

TEST_CASE("auto-zoom frames by X-Plane's view width") {
    Fixture f;
    protocol::Intent zoomed = intent(1, true, 1, kTower, "EZY41PR");
    // A small share, so the zoom stays under its limit.
    zoomed.autoZoom = 0.2;
    f.core.received(zoomed, kXplaneView, kT0);
    CHECK(f.core.frame(kT0, 1.68).zoom ==
          doctest::Approx(0.2 * 1.68 * 2000 / rig::kDefaultSpanM).epsilon(0.01));
}

// --- Look and zoom keys (issue #31, ADR 0012)

TEST_CASE("a frame moves the target on screen by the intent's nudge") {
    Fixture f;
    protocol::Intent nudged = intent(1, true, 1, kTower, "EZY41PR");
    nudged.nudge = {0.25, 0};
    f.core.received(nudged, kXplaneView, kT0);
    CHECK(f.core.frame(kT0, 1.68).aim.headingDeg ==
          doctest::Approx(360 - std::atan(0.25 * 1.68 / 2) * 180 / std::numbers::pi));
}

TEST_CASE("a key while holding is taken from X-Plane") {
    Fixture f;
    f.hold();
    CHECK(f.core.keyDown(sim::Key::ZoomIn, kT0));
}

TEST_CASE("a key while holding is counted") {
    Fixture f;
    f.hold();
    f.core.keyDown(sim::Key::LookLeft, kT0);
    CHECK(f.core.report(kXplaneView).keys.lookLeft == 1);
}

TEST_CASE("a key without the camera is left to X-Plane") {
    Fixture f;
    CHECK_FALSE(f.core.keyDown(sim::Key::ZoomIn, kT0));
}

TEST_CASE("a key without the camera is not counted") {
    Fixture f;
    f.core.keyDown(sim::Key::ZoomIn, kT0);
    CHECK(f.core.report(kXplaneView).keys.zoomIn == 0);
}

TEST_CASE("a key let go and pressed again is counted again") {
    Fixture f;
    f.hold();
    f.core.keyDown(sim::Key::ZoomIn, kT0);
    f.core.keyUp(sim::Key::ZoomIn);
    f.core.keyDown(sim::Key::ZoomIn, kT0 + 1ms);
    CHECK(f.core.report(kXplaneView).keys.zoomIn == 2);
}

TEST_CASE("a target report carries the zoom the camera showed") {
    Fixture f;
    f.hold("EZY41PR");
    const double shown = f.core.frame(kT0, rig::kViewWidthPerRange).zoom;
    CHECK(f.core.report(kXplaneView).target->zoom == shown);
}

TEST_CASE("a target report carries where the aircraft is in the view") {
    Fixture f;
    f.hold("EZY41PR");
    f.core.frame(kT0, rig::kViewWidthPerRange);
    const auto target = f.core.report(kXplaneView).target.value();
    CHECK(target.rightShare.value() == doctest::Approx(0).scale(1).epsilon(1e-3));
    CHECK(target.upShare.value() == doctest::Approx(0).scale(1).epsilon(1e-3));
}

namespace {

// X-Plane's local frame as a tangent frame at `reference`: +x east, +y up, -z north there.
xplane::ToLocal localFrameAt(rig::GeoPoint reference) {
    return [reference](rig::GeoPoint p) {
        const rig::Enu e = rig::toEnu(reference, p);
        return xplane::Local{e.eastM, e.upM, -e.northM};
    };
}

// The heading and pitch from `from` to `to`, both in X-Plane's local frame.
rig::Aim localAimAlong(xplane::Local from, xplane::Local to) {
    const double dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    const double heading = std::atan2(dx, -dz) * 180 / std::numbers::pi;
    return {heading < 0 ? heading + 360 : heading,
            std::atan2(dy, std::hypot(dx, dz)) * 180 / std::numbers::pi};
}

// EGLL's tower, and an arrival 11.9 km out on the 27R approach, about 600 m up.
const rig::GeoPoint kEgllTower{51.471816, -0.465447, 115.7};
const rig::GeoPoint kOnFinal{51.4775, -0.2945, 640};
// X-Plane's reference point near a user's aircraft at Gatwick, 45 km south-east of the tower.
const rig::GeoPoint kAtGatwick{51.1537, -0.1821, 60};

}  // namespace

TEST_CASE("the aim is unchanged when X-Plane's reference point is the camera") {
    const auto toLocal = localFrameAt(kEgllTower);
    const rig::Aim aim{263.5, -4.2};
    const rig::Aim local = xplane::localAim(kEgllTower, aim, toLocal);
    CHECK(local.headingDeg == doctest::Approx(aim.headingDeg).epsilon(1e-7));
    CHECK(local.pitchDeg == doctest::Approx(aim.pitchDeg).epsilon(1e-7));
}

TEST_CASE("the aim is turned into X-Plane's local frame when its reference point is far from the camera") {
    const auto toLocal = localFrameAt(kAtGatwick);
    const rig::Aim world = rig::aimAt(rig::toEnu(kEgllTower, kOnFinal));
    const rig::Aim wanted = localAimAlong(toLocal(kEgllTower), toLocal(kOnFinal));
    // Uncorrected, the frames' turn alone is a quarter of a degree: at auto-zoom's limit the
    // view is a few degrees across, so the aircraft sat well off the middle (PC test, 18 Dec).
    CHECK(std::hypot(world.headingDeg - wanted.headingDeg, world.pitchDeg - wanted.pitchDeg) > 0.2);

    const rig::Aim local = xplane::localAim(kEgllTower, world, toLocal);
    CHECK(local.headingDeg == doctest::Approx(wanted.headingDeg).epsilon(1e-6));
    CHECK(local.pitchDeg == doctest::Approx(wanted.pitchDeg).epsilon(1e-6));
}

TEST_CASE("X-Plane's own view is read back into the camera's frame") {
    const auto toLocal = localFrameAt(kAtGatwick);
    for (const rig::Aim aim :
         {rig::Aim{0, 0}, rig::Aim{88, -12}, rig::Aim{263.5, 4.2}, rig::Aim{359.9, -60}}) {
        CAPTURE(aim.headingDeg);
        CAPTURE(aim.pitchDeg);
        const rig::Aim back =
            xplane::worldAim(kEgllTower, xplane::localAim(kEgllTower, aim, toLocal), toLocal);
        CHECK(std::fmod(back.headingDeg - aim.headingDeg + 540, 360) - 180 ==
              doctest::Approx(0).epsilon(1e-6).scale(1));
        CHECK(back.pitchDeg == doctest::Approx(aim.pitchDeg).epsilon(1e-6).scale(1));
    }
}

// --- Spyglass's keys, as MSFS's (ADR 0012 rule 6)

namespace {

constexpr int kCtrlDown = xplane::kControlFlag | xplane::kDownFlag;

}  // namespace

TEST_CASE("Ctrl+Left pressed looks left") {
    CHECK(xplane::sniffed(xplane::kVkLeft, kCtrlDown) == xplane::SniffedKey{sim::Key::LookLeft, true});
}

TEST_CASE("Ctrl+Right pressed looks right") {
    CHECK(xplane::sniffed(xplane::kVkRight, kCtrlDown) == xplane::SniffedKey{sim::Key::LookRight, true});
}

TEST_CASE("Ctrl+Up pressed looks up") {
    CHECK(xplane::sniffed(xplane::kVkUp, kCtrlDown) == xplane::SniffedKey{sim::Key::LookUp, true});
}

TEST_CASE("Ctrl+Down pressed looks down") {
    CHECK(xplane::sniffed(xplane::kVkDown, kCtrlDown) == xplane::SniffedKey{sim::Key::LookDown, true});
}

TEST_CASE("Ctrl+Page Up pressed zooms in") {
    CHECK(xplane::sniffed(xplane::kVkPageUp, kCtrlDown) == xplane::SniffedKey{sim::Key::ZoomIn, true});
}

TEST_CASE("Ctrl+Page Down pressed zooms out") {
    CHECK(xplane::sniffed(xplane::kVkPageDown, kCtrlDown) == xplane::SniffedKey{sim::Key::ZoomOut, true});
}

TEST_CASE("an arrow without Ctrl is X-Plane's") {
    CHECK_FALSE(xplane::sniffed(xplane::kVkLeft, xplane::kDownFlag).has_value());
}

TEST_CASE("another key with Ctrl is X-Plane's") { CHECK_FALSE(xplane::sniffed('A', kCtrlDown).has_value()); }

TEST_CASE("a key repeat, with neither flag, is still a press") {
    CHECK(xplane::sniffed(xplane::kVkLeft, xplane::kControlFlag) ==
          xplane::SniffedKey{sim::Key::LookLeft, true});
}

TEST_CASE("a release counts without Ctrl, which may be let go first") {
    CHECK(xplane::sniffed(xplane::kVkLeft, xplane::kUpFlag) == xplane::SniffedKey{sim::Key::LookLeft, false});
}

// --- The other aircraft, for `labels all` (ADR 0015)

namespace {

constexpr double kXplaneWidth = 1.155;  // a 60° field of view

struct Others : Fixture {
    Clock::time_point now = kT0;
    std::vector<xplane::TcasAircraft> aircraft;

    explicit Others(std::optional<protocol::Others> wanted = protocol::Others::ALL,
                    std::optional<std::string> target = std::nullopt,
                    std::optional<double> nearbyNm = std::nullopt) {
        auto i = intent(1, true, 1, kTower, std::move(target));
        i.others = wanted;
        i.nearbyNm = nearbyNm;
        core.received(i, kXplaneView, now);
    }

    // `callsign` is `ahead` metres along the view and `right` of it, level with the camera.
    void place(const std::string& callsign, double ahead, double right = 0) {
        aircraft.push_back({.modeS = static_cast<std::uint32_t>(aircraft.size() + 1),
                            .flightId = callsign,
                            .icaoType = "A320",
                            .position = at(ahead, right),
                            .headingDeg = std::nullopt});
    }
    static rig::GeoPoint at(double ahead, double right) {
        const rig::GeoPoint camera{kTower.latDeg, kTower.lonDeg, kTower.altM};
        return rig::shifted(rig::shifted(camera, kTower.headingDeg, ahead, 0), kTower.headingDeg + 90, right,
                            0);
    }

    // As the plugin does for each frame.
    void step(Clock::duration by = 16ms) {
        now += by;
        if (core.trafficWanted()) core.traffic(aircraft, now);
        core.frame(now, kXplaneWidth);
    }
    std::optional<std::vector<std::string>> seen() {
        const auto others = core.report(kXplaneView).others;
        if (!others) return std::nullopt;
        std::vector<std::string> names;
        for (const auto& a : others->aircraft) names.push_back(a.callsign);
        return names;
    }
};

using Names = std::vector<std::string>;

}  // namespace

TEST_CASE("the aircraft in the view and near the camera are reported, nearest first") {
    Others o;
    o.place("BAW613", 5000);
    o.place("DLH1", 1000);
    o.place("FAR1", 6000);
    o.place("BEHIND1", -1000);
    o.place("BESIDE1", 1000, 900);
    o.step();
    CHECK(o.seen() == Names{"DLH1", "BAW613"});
}

TEST_CASE("another aircraft is reported with its type, size, height and place in X-Plane's view") {
    Others o;
    o.place("BAW613", 1000, 100);
    o.step();
    const auto others = o.core.report(kXplaneView).others.value();
    CHECK(others.zoom == kTower.zoom);
    const auto& a = others.aircraft.at(0);
    CHECK(a.aircraftType == "A320");
    CHECK(a.spanM.value() == doctest::Approx(35.8).epsilon(0.01));
    CHECK(a.altM == doctest::Approx(kTower.altM).epsilon(0.01));
    CHECK(a.rangeM == doctest::Approx(1005).epsilon(0.001));
    CHECK(a.rightShare == doctest::Approx(0.1 * kTower.zoom / kXplaneWidth).epsilon(0.02));
}

TEST_CASE("the other aircraft are reported only when asked for") {
    Others o(std::nullopt);
    o.place("BAW613", 1000);
    o.step();
    CHECK_FALSE(o.core.trafficWanted());
    CHECK_FALSE(o.seen().has_value());
    CHECK(o.core.reportEvery() == xplane::kReportEvery);
}

TEST_CASE("the aircraft behind the camera are reported for the Stream Deck, without the labels' others") {
    Others o(std::nullopt, std::nullopt, 10);
    o.place("BEHIND1", -1000);
    o.place("AHEAD1", 3000);
    o.step();
    o.step();
    CHECK_FALSE(o.seen().has_value());
    const auto nearby = o.core.nearbyReport(o.now).value().aircraft;
    CHECK_FALSE(o.core.nearbyReport(o.now + 900ms));
    CHECK(o.core.nearbyReport(o.now + 1s));
    REQUIRE(nearby.size() == 2);
    CHECK(nearby[0].callsign == "BEHIND1");
    CHECK(nearby[0].aircraftType == "A320");
    CHECK(nearby[0].rangeM == doctest::Approx(1000).epsilon(0.01));
    CHECK(nearby[0].bearingDeg == doctest::Approx(std::fmod(kTower.headingDeg + 180, 360)).epsilon(0.01));
    CHECK(nearby[1].bearingDeg == doctest::Approx(kTower.headingDeg).epsilon(0.01));
    CHECK(o.core.reportEvery() == xplane::kReportEvery);
}

TEST_CASE("the followed aircraft is reported with where it is in its flight, far away too") {
    Others o(std::nullopt, "BAW1234A", 10);  // Longer than TCAS gives.
    const auto far = Others::at(13 * 1852, 0);
    o.place("BAW1234", 13 * 1852);
    o.aircraft[0].aboveGroundM = 2500;
    o.traffic.aircraft["BAW1234A"] = far;
    o.step();
    o.step();
    const auto report = o.core.report(kXplaneView);
    CHECK(o.core.nearbyReport(o.now).value().aircraft.empty());
    CHECK(report.target.value().phase == protocol::AircraftPhase::FLYING);
}

TEST_CASE("the other aircraft go with the camera") {
    Others o;
    o.place("BAW613", 1000);
    o.step();
    CHECK(o.core.reportEvery() == xplane::kOthersReportEvery);
    o.core.lost();
    CHECK_FALSE(o.core.trafficWanted());
    CHECK_FALSE(o.seen().has_value());
}

TEST_CASE("the aircraft followed isn't among the others, even when X-Plane cuts its callsign short") {
    Others o(protocol::Others::ALL, "BAW123AB");
    o.traffic.aircraft["BAW123AB"] = Others::at(1000, 0);
    o.place("BAW123A", 1000);
    o.place("DLH1", 1100);
    for (int i = 0; i < 600; ++i) o.step();
    CHECK(o.seen() == Names{"DLH1"});
}

TEST_CASE("only the aircraft that have moved are reported when the parked ones aren't wanted") {
    Others o(protocol::Others::ACTIVE);
    o.place("PARKED1", 1000);
    o.place("TAXI1", 1200);
    o.step();
    CHECK(o.seen() == Names{});
    o.aircraft[1].position = Others::at(1200 + sim::kActiveM + 1, 0);
    o.step();
    CHECK(o.seen() == Names{"TAXI1"});
}

TEST_CASE("an aircraft X-Plane no longer lists is soon gone") {
    Others o;
    o.place("BAW613", 1000);
    o.step();
    o.aircraft.clear();
    o.step(xplane::kNeighbourTuning.stale + 1ms);
    CHECK(o.seen() == Names{});
}

TEST_CASE("a report with as many aircraft as there can be fits a datagram") {
    Others o(protocol::Others::ALL, "EZY41PR", 10);
    o.traffic.aircraft["EZY41PR"] = Others::at(3000, 0);
    for (int i = 0; i < 63; ++i)
        o.place("ABC" + std::to_string(1000 + i), 3333.3333 + i * 11.111, 500.123 - i * 15.777);
    for (int i = 0; i < 600; ++i) o.step();
    auto report = o.core.report(kXplaneView);
    // The longest there is.
    report.target.value().phase = protocol::AircraftPhase::DEPARTING;
    CHECK(report.others->aircraft.size() == xplane::kMostOthers);
    const std::string datagram = link::encode(report);
    CHECK(datagram.size() < link::kMaxDatagram * 9 / 10);
    CHECK(std::holds_alternative<protocol::XplaneState>(link::parseXplaneState(datagram)));
    auto nearby = o.core.nearbyReport(o.now).value();
    CHECK(nearby.aircraft.size() == xplane::kMostNearby);
    for (auto& a : nearby.aircraft) {
        a.phase = protocol::AircraftPhase::DEPARTING;
        a.altM = -10000;
        a.headingDeg = 359;
        a.rangeM = 99999;
        a.bearingDeg = 359.9;
    }
    const std::string own = link::encode(nearby);
    CHECK(own.size() < link::kMaxDatagram * 9 / 10);
    const auto parsed = std::get<link::FromXplane>(link::parseFromXplane(own));
    CHECK(std::holds_alternative<protocol::XplaneNearby>(parsed));
}

// --- Drawing the labels in X-Plane's picture (ADR 0015 rule 15)

namespace {

constexpr label::Pixels kPicture{1920, 1080};

// X-Plane's local frame, with its reference point at the camera.
const xplane::ToLocal kToLocal = localFrameAt({kTower.latDeg, kTower.lonDeg, kTower.altM});

// The matrices of a camera there with `kTower`'s aim and zoom, in a view `widthPerRange` wide at zoom 1.
xplane::Screen screenFor(double widthPerRange = kXplaneWidth) {
    const double h = kTower.headingDeg * std::numbers::pi / 180, p = kTower.pitchDeg * std::numbers::pi / 180;
    const double right[] = {std::cos(h), 0, std::sin(h)};
    const double ahead[] = {std::cos(p) * std::sin(h), std::sin(p), -std::cos(p) * std::cos(h)};
    const double up[] = {right[1] * ahead[2] - right[2] * ahead[1], right[2] * ahead[0] - right[0] * ahead[2],
                         right[0] * ahead[1] - right[1] * ahead[0]};
    xplane::Screen s{.world = {}, .projection = {}, .picture = kPicture};
    for (std::size_t i = 0; i < 3; ++i) {
        s.world[4 * i] = static_cast<float>(right[i]);
        s.world[4 * i + 1] = static_cast<float>(up[i]);
        s.world[4 * i + 2] = static_cast<float>(-ahead[i]);
    }
    s.world[15] = 1;
    s.projection[0] = static_cast<float>(2 * kTower.zoom / widthPerRange);
    s.projection[5] = s.projection[0] * static_cast<float>(kPicture.x) / static_cast<float>(kPicture.y);
    s.projection[10] = -1;
    s.projection[11] = -1;
    return s;
}

protocol::XplaneLabels labelsFor(std::optional<protocol::LabelStyle> style,
                                 std::vector<protocol::LabelFlight> flights = {}) {
    return {.flights = std::move(flights),
            .night = false,
            .seq = 1,
            .style = style,
            .type = protocol::XplaneLabelsType::XPLANE_LABELS,
            .v = 2};
}

const protocol::LabelFlight kFlight{.aircraftType = "A20N",
                                    .callsign = "BAW613",
                                    .destination = "EGLL",
                                    .operatorCode = "",
                                    .origin = "KJFK",
                                    .radioCallsign = "",
                                    .wake = "M"};

// `Others`, whose plugin draws the labels.
struct Drawn : Others {
    explicit Drawn(std::optional<protocol::LabelStyle> style = protocol::LabelStyle::CARD,
                   std::optional<protocol::Others> wanted = protocol::Others::ALL,
                   std::optional<std::string> target = std::nullopt)
        : Others(wanted, std::move(target)) {
        core.drawsLabels(true);
        core.received(labelsFor(style, {kFlight}));
    }
    std::vector<label::Shown> labels() { return core.labels(screenFor(), kToLocal, now); }
};

}  // namespace

TEST_CASE("an aircraft is found in X-Plane's picture with its matrices") {
    const auto spot = xplane::spotIn(screenFor(), kToLocal(Others::at(1000, 100)), 40).value();
    // The view points 5 degrees down, so the aircraft is a little nearer along it, and above the middle.
    const double along = 1000 * std::cos(5 * std::numbers::pi / 180);
    CHECK(spot.rightShare == doctest::Approx(100 * kTower.zoom / kXplaneWidth / along).epsilon(0.002));
    CHECK(spot.upShare ==
          doctest::Approx(std::tan(5 * std::numbers::pi / 180) * kTower.zoom / kXplaneWidth).epsilon(0.01));
    CHECK(spot.spanShare == doctest::Approx(40 * kTower.zoom / kXplaneWidth / along).epsilon(0.002));
}

TEST_CASE("an aircraft behind the camera has no place in the picture") {
    CHECK_FALSE(xplane::spotIn(screenFor(), kToLocal(Others::at(-1000, 0)), 40).has_value());
}

TEST_CASE("a wider field of view makes the labelled aircraft smaller") {
    const auto at = kToLocal(Others::at(1000, 0));
    CHECK(xplane::spotIn(screenFor(2 * kXplaneWidth), at, 40)->spanShare ==
          doctest::Approx(xplane::spotIn(screenFor(), at, 40)->spanShare / 2));
}

TEST_CASE("a tag says what the app knows of the flight, and goes under its aircraft") {
    Drawn d;
    d.place("BAW613", 1000);
    d.step();
    const auto labels = d.labels();
    REQUIRE(labels.size() == 1);
    const auto& tag = std::get<label::Tag>(labels[0].look.what);
    CHECK(tag.callsign == "BAW613");
    CHECK(tag.route == "JFK - LHR");
    CHECK(tag.aircraft == "A20N");
    CHECK(tag.altitude == "350 ft");
    CHECK(labels[0].look.below);
    const auto spot = xplane::spotIn(screenFor(), kToLocal(d.aircraft[0].position), 36).value();
    const double y = kPicture.y / 2.0 - spot.upShare * kPicture.x;
    CHECK(labels[0].at.x + labels[0].look.size.x / 2 == doctest::Approx(kPicture.x / 2).epsilon(0.002));
    CHECK(labels[0].at.y > y);
    CHECK(labels[0].at.y < y + 40);
}

TEST_CASE("an aircraft the app hasn't described has a tag with what X-Plane knows") {
    Drawn d;
    d.place("DLH1", 1000);
    d.step();
    const auto tag = std::get<label::Tag>(d.labels().at(0).look.what);
    CHECK(tag.aircraft == "A320");
    CHECK(tag.route.empty());
}

TEST_CASE("the followed aircraft has the card, once the camera has settled on it") {
    Drawn d(protocol::LabelStyle::CARD, std::nullopt);
    d.traffic.aircraft["BAW613"] = Others::at(1000, 250);
    d.step();
    d.core.received(intent(2, true, 1, kTower, "BAW613"), kXplaneView, d.now);
    d.step();
    CHECK(d.core.labelsShown());
    CHECK(d.labels().empty());
    for (int i = 0; i < 600; ++i) d.step();
    const auto labels = d.labels();
    REQUIRE(labels.size() == 1);
    const auto& card = std::get<label::Card>(labels[0].look.what);
    CHECK(card.airline == "British Airways");
    CHECK(card.destination.value().code == "LHR");
}

TEST_CASE("the radar style has a box for each, the followed aircraft's first") {
    Drawn d(protocol::LabelStyle::RADAR, protocol::Others::ALL, "BAW613");
    d.traffic.aircraft["BAW613"] = Others::at(1500, 0);
    d.place("BAW613", 1500);
    d.place("DLH1", 1000, 100);
    for (int i = 0; i < 600; ++i) d.step();
    const auto labels = d.labels();
    REQUIRE(labels.size() == 2);
    const auto& first = std::get<label::RadarTag>(labels[0].look.what);
    CHECK(first.followed);
    CHECK(first.callsign == "BAW613");
    CHECK(first.wake == "M");
    CHECK_FALSE(std::get<label::RadarTag>(labels[1].look.what).followed);
}

TEST_CASE("no labels are drawn while they are off, or without the camera") {
    Drawn d;
    d.place("BAW613", 1000);
    d.step();
    CHECK(d.core.labelsShown());
    SUBCASE("off") { d.core.received(labelsFor(std::nullopt)); }
    SUBCASE("the view changed") { d.core.lost(); }
    SUBCASE("the plugin can't") { d.core.drawsLabels(false); }
    CHECK_FALSE(d.core.labelsShown());
    CHECK(d.labels().empty());
}

TEST_CASE("the app is told whether the plugin draws the labels, and then less often where the others are") {
    Drawn d;
    CHECK(d.core.report(kXplaneView).drawsLabels == true);
    CHECK(d.core.reportEvery() == xplane::kReportEvery);
    d.core.drawsLabels(false);
    CHECK(d.core.report(kXplaneView).drawsLabels == false);
    CHECK(d.core.reportEvery() == xplane::kOthersReportEvery);
}
