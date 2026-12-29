#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <numbers>

#include "../support/fake_traffic.h"
#include "spyglass/rig/rig.h"

using namespace spyglass::rig;
using namespace std::chrono_literals;
namespace testing = spyglass::testing;

namespace {

const GeoPoint kTower{51.154355, -0.183988, 106.1};
const Aim kResting{269, -5};

Intent intentFor(const char* callsign, GeoPoint camera = kTower) {
    return {camera, callsign ? Callsign::parse(callsign) : std::nullopt, kResting, 2.5};
}

const Clock::time_point kT0 = Clock::time_point{} + std::chrono::hours(1);

Intent autoZoomFor(const char* callsign) {
    Intent intent = intentFor(callsign);
    intent.autoZoom = kAutoZoomShare;
    return intent;
}

constexpr Enu kEast{1000, 0, 0};
constexpr Enu kSouth{0, -1000, 0};

constexpr auto kFrame = 10ms;

// Steps `rig` every `kFrame` after `from` until `to`, and returns the last shot.
Shot runUntil(Rig& rig, const Intent& intent, Clock::time_point from, Clock::time_point to) {
    Shot shot{};
    for (auto t = from + kFrame; t <= to; t += kFrame) shot = rig.step(intent, t);
    return shot;
}

// The shot once the camera has glided to where `intent` wants it (issue #40), stepping every kFrame from
// kT0 for 10 s.
Shot settled(Rig& rig, const Intent& intent) { return runUntil(rig, intent, kT0, kT0 + 10s); }

}  // namespace

TEST_CASE("with no target the state is None") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(intentFor(nullptr), kT0).state == TargetState::None);
}

TEST_CASE("with no target the camera holds its resting heading") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(intentFor(nullptr), kT0).aim.headingDeg == doctest::Approx(269));
}

TEST_CASE("with no target the camera holds its resting pitch") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(intentFor(nullptr), kT0).aim.pitchDeg == doctest::Approx(-5));
}

TEST_CASE("with no target the zoom is the intent's") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(intentFor(nullptr), kT0).zoom == doctest::Approx(2.5));
}

TEST_CASE("a target in the sim is Tracking") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).state == TargetState::Tracking);
}

TEST_CASE("a tracked target is aimed at") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).aim.headingDeg == doctest::Approx(90));
}

TEST_CASE("a tracked target above the camera is aimed up at") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {1000, 0, 1000});
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).aim.pitchDeg == doctest::Approx(45));
}

TEST_CASE("a tracked target keeps the intent's zoom") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).zoom == doctest::Approx(2.5));
}

TEST_CASE("a tracked target that moves is followed") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.place("EZY41PR", kTower, kSouth);
    CHECK(settled(rig, intentFor("EZY41PR")).aim.headingDeg == doctest::Approx(180));
}

TEST_CASE("the aim is from the intent's camera, which can move") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    const GeoPoint eastOfTarget = fromEnu(kTower, {2000, 0, 0});
    CHECK(rig.step(intentFor("EZY41PR", eastOfTarget), kT0).aim.headingDeg ==
          doctest::Approx(270).epsilon(1e-4));
}

TEST_CASE("a target that leaves the sim is NotFound") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.aircraft.clear();
    CHECK(rig.step(intentFor("EZY41PR"), kT0).state == TargetState::NotFound);
}

TEST_CASE("a target that leaves the sim is aimed at where it was last found") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.place("EZY41PR", kTower, kSouth);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.aircraft.clear();
    CHECK(settled(rig, intentFor("EZY41PR")).aim.headingDeg == doctest::Approx(180));
}

TEST_CASE("a missing target is aimed at from the camera's new position") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.aircraft.clear();
    const GeoPoint eastOfTarget = fromEnu(kTower, {2000, 0, 0});
    CHECK(rig.step(intentFor("EZY41PR", eastOfTarget), kT0).aim.headingDeg ==
          doctest::Approx(270).epsilon(1e-4));
}

TEST_CASE("a missing target keeps the intent's zoom") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).zoom == doctest::Approx(2.5));
}

TEST_CASE("a target found again is Tracking") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.aircraft.clear();
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.place("EZY41PR", kTower, kSouth);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).state == TargetState::Tracking);
}

TEST_CASE("a target never found holds the resting aim") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PY"), kT0).aim.headingDeg == doctest::Approx(269));
}

TEST_CASE("switching target aims at the new one") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(settled(rig, intentFor("BAW31A")).aim.headingDeg == doctest::Approx(180));
}

TEST_CASE("clearing the target returns to the resting aim, not the last aim") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(settled(rig, intentFor(nullptr)).aim.headingDeg == doctest::Approx(269));
}

// Until the sim finds a new target the camera holds where it is: heading for the resting aim meanwhile
// was a detour (issue #40).
TEST_CASE("switching to a target not found yet holds the camera where it is") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(settled(rig, intentFor("EZY41PY")).aim.headingDeg == doctest::Approx(90));
}

TEST_CASE("switching to a target not found yet holds the zoom") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(autoZoomFor("EZY41PR"), kT0);
    const double zoom = rig.step(autoZoomFor("EZY41PR"), kT0 + kFrame).zoom;
    CHECK(runUntil(rig, autoZoomFor("EZY41PY"), kT0 + kFrame, kT0 + 2s).zoom == doctest::Approx(zoom));
}

TEST_CASE("a new target is found from where the camera is once the sim finds it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 1s);
    traffic.place("BAW31A", kTower, {1000, -50, 0});  // about 3° right of EZY41PR
    double widest = 2.5;
    for (auto t = kT0 + 1s + kFrame; t <= kT0 + 4s; t += kFrame)
        widest = std::min(widest, rig.step(intentFor("BAW31A"), t).zoom);
    CHECK(widest == doctest::Approx(2.5));
}

TEST_CASE("reselecting a cleared target that has left the sim doesn't aim where it was last found") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    rig.step(intentFor(nullptr), kT0);
    traffic.aircraft.clear();
    CHECK_FALSE(rig.step(intentFor("EZY41PR"), kT0).rangeM.has_value());
}

TEST_CASE(
    "reselecting a target after switching away, once it has left the sim, doesn't aim where it was last "
    "found") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    rig.step(intentFor("EZY41PY"), kT0);
    traffic.aircraft.clear();
    CHECK_FALSE(rig.step(intentFor("EZY41PR"), kT0).rangeM.has_value());
}

TEST_CASE("a position that isn't a number is BadPosition") {
    testing::FakeTraffic traffic;
    traffic.aircraft["EZY41PR"] = {std::numeric_limits<double>::quiet_NaN(), 0, 0};
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).state == TargetState::BadPosition);
}

TEST_CASE("a position that isn't a number never reaches the aim") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.aircraft["EZY41PR"] = {0, std::numeric_limits<double>::infinity(), 0};
    CHECK(rig.step(intentFor("EZY41PR"), kT0).aim.headingDeg == doctest::Approx(90));
}

TEST_CASE("a tracked target's range is its straight-line distance") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {300, 400, 1200});
    Rig rig(traffic);
    CHECK(rig.step(intentFor("EZY41PR"), kT0).rangeM.value_or(-1) == doctest::Approx(1300));
}

TEST_CASE("a missing target's range is to where it was last found") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.aircraft.clear();
    CHECK(rig.step(intentFor("EZY41PR"), kT0).rangeM.value_or(-1) == doctest::Approx(1000));
}

TEST_CASE("with no target there is no range") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK_FALSE(rig.step(intentFor(nullptr), kT0).rangeM.has_value());
}

TEST_CASE("a target never found has no range") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK_FALSE(rig.step(intentFor("EZY41PY"), kT0).rangeM.has_value());
}

TEST_CASE("a target with a bad position keeps the range to where it was last found") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.aircraft["EZY41PR"] = {std::numeric_limits<double>::quiet_NaN(), 0, 0};
    CHECK(rig.step(intentFor("EZY41PR"), kT0).rangeM.value_or(-1) == doctest::Approx(1000));
}

TEST_CASE("auto-zoom magnifies by the target's distance over the framing distance") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {800, 0, 0});
    Rig rig(traffic);
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0).zoom ==
          doctest::Approx((kAutoZoomShare * kViewWidthPerRange) * 800 / kDefaultSpanM).epsilon(0.001));
}

TEST_CASE("auto-zoom doesn't zoom out past normal for a close target") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {kDefaultSpanM / 2, 0, 0});
    Rig rig(traffic);
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0).zoom == doctest::Approx(1));
}

TEST_CASE("auto-zoom stops at its limit for a far target") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {20000, 0, 0});
    Rig rig(traffic);
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0).zoom == doctest::Approx(kMaxAutoZoom));
}

TEST_CASE("auto-zoom with no target uses the intent's zoom") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(autoZoomFor(nullptr), kT0).zoom == doctest::Approx(2.5));
}

TEST_CASE("auto-zoom with a target never found uses the intent's zoom") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0).zoom == doctest::Approx(2.5));
}

TEST_CASE("auto-zoom keeps the zoom for where a missing target was last found") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {800, 0, 0});
    Rig rig(traffic);
    rig.step(autoZoomFor("EZY41PR"), kT0);
    traffic.aircraft.erase("EZY41PR");
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0 + 100ms).zoom ==
          doctest::Approx((kAutoZoomShare * kViewWidthPerRange) * 800 / kDefaultSpanM).epsilon(0.001));
}

// From rest, the zoom's rate builds up over kSpeedUpSeconds: one 250 ms frame reaches a rate of
// 0.25 / kSpeedUpSeconds of full, and moves at that rate for the frame.
const double kFirstQuarterSecond = std::pow(kZoomRatePerSecond, 0.25 * 0.25 / kSpeedUpSeconds);

TEST_CASE("a zoom change starts slowly") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {3200, 0, 0});
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0 + 250ms).zoom == doctest::Approx(2.5 * kFirstQuarterSecond));
}

TEST_CASE("a zoom change down starts slowly") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {3200, 0, 0});
    Rig rig(traffic);
    rig.step(autoZoomFor("EZY41PR"), kT0);
    CHECK(rig.step(intentFor("EZY41PR"), kT0 + 250ms).zoom ==
          doctest::Approx(kMaxAutoZoom / kFirstQuarterSecond));
}

TEST_CASE("an eased zoom stops at the one wanted") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {3 * kDefaultSpanM / (kAutoZoomShare * kViewWidthPerRange), 0, 0});
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(settled(rig, autoZoomFor("EZY41PR")).zoom == doctest::Approx(3).epsilon(0.001));
}

TEST_CASE("the zoom is set at once after a gap between frames") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {3200, 0, 0});
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0 + kZoomEaseGap + 1ms).zoom == doctest::Approx(kMaxAutoZoom));
}

TEST_CASE("the zoom eases over a gap just within the limit") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {3200, 0, 0});
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(rig.step(autoZoomFor("EZY41PR"), kT0 + kZoomEaseGap).zoom < 16);
}

TEST_CASE("clearing the target eases the zoom back to the intent's") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {3200, 0, 0});
    Rig rig(traffic);
    rig.step(autoZoomFor("EZY41PR"), kT0);
    CHECK(rig.step(autoZoomFor(nullptr), kT0 + 250ms).zoom ==
          doctest::Approx(kMaxAutoZoom / kFirstQuarterSecond));
}

TEST_CASE("auto-zoom frames an aircraft by its wingspan") {
    testing::FakeTraffic traffic;
    traffic.place("UAE1CL", kTower, {1100, 0, 0});
    traffic.airframes["UAE1CL"] = {"A388", 80};
    Rig rig(traffic);
    CHECK(rig.step(autoZoomFor("UAE1CL"), kT0).zoom ==
          doctest::Approx((kAutoZoomShare * kViewWidthPerRange) * 1100 / 80).epsilon(0.001));
}

TEST_CASE("auto-zoom frames an aircraft of unknown span as the default span") {
    testing::FakeTraffic traffic;
    traffic.place("UAE1CL", kTower, {800, 0, 0});
    Rig rig(traffic);
    CHECK(rig.step(autoZoomFor("UAE1CL"), kT0).zoom ==
          doctest::Approx((kAutoZoomShare * kViewWidthPerRange) * 800 / kDefaultSpanM).epsilon(0.001));
}

TEST_CASE("a shot carries the target's airframe") {
    testing::FakeTraffic traffic;
    traffic.place("UAE1CL", kTower, {1100, 0, 0});
    traffic.airframes["UAE1CL"] = {"A388", 80};
    Rig rig(traffic);
    CHECK(rig.step(intentFor("UAE1CL"), kT0).airframe == Airframe{"A388", 80});
}

TEST_CASE("a missing target keeps the span it was last found with") {
    testing::FakeTraffic traffic;
    traffic.place("UAE1CL", kTower, {1100, 0, 0});
    traffic.airframes["UAE1CL"] = {"A388", 80};
    Rig rig(traffic);
    rig.step(autoZoomFor("UAE1CL"), kT0);
    traffic.aircraft.erase("UAE1CL");
    traffic.airframes.erase("UAE1CL");
    CHECK(rig.step(autoZoomFor("UAE1CL"), kT0 + 100ms).zoom ==
          doctest::Approx((kAutoZoomShare * kViewWidthPerRange) * 1100 / 80).epsilon(0.001));
}

TEST_CASE("a shot with no target has no airframe") {
    testing::FakeTraffic traffic;
    traffic.airframes["UAE1CL"] = {"A388", 80};
    Rig rig(traffic);
    CHECK(rig.step(intentFor(nullptr), kT0).airframe == Airframe{});
}

TEST_CASE("the aim on an aircraft is ahead along its heading by its share of the span") {
    const Enu e = toEnu(kTower, aimOn(kTower, 90, 50, 0));
    CHECK(e.eastM == doctest::Approx(kAimForwardSpan * 50));
}

TEST_CASE("the aim on an aircraft of unknown span is ahead by the default span's share") {
    const Enu e = toEnu(kTower, aimOn(kTower, 0, std::nullopt, 0));
    CHECK(e.northM == doctest::Approx(kAimForwardSpan * kDefaultSpanM));
}

TEST_CASE("the aim on an aircraft is raised by the share asked for") {
    const Enu e = toEnu(kTower, aimOn(kTower, 0, 50, 0.1));
    CHECK(e.upM == doctest::Approx(5).epsilon(1e-6));
}

TEST_CASE("the aim on an aircraft of unknown heading isn't moved along the ground") {
    const Enu e = toEnu(kTower, aimOn(kTower, std::nullopt, 50, 0));
    CHECK(std::hypot(e.eastM, e.northM) == doctest::Approx(0).epsilon(1e-9));
}

TEST_CASE("the aim on an aircraft whose heading isn't a number isn't moved along the ground") {
    const Enu e = toEnu(kTower, aimOn(kTower, std::numeric_limits<double>::quiet_NaN(), 50, 0));
    CHECK(std::hypot(e.eastM, e.northM) == doctest::Approx(0).epsilon(1e-9));
}

TEST_CASE("auto-zoom fills the share of the view's width it is given") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {800, 0, 0});
    Rig rig(traffic);
    Intent intent = autoZoomFor("EZY41PR");
    intent.autoZoom = kSpotterShare;
    CHECK(rig.step(intent, kT0).zoom ==
          doctest::Approx(kSpotterShare * kViewWidthPerRange * 800 / kDefaultSpanM));
}

namespace {

// The angle a nudge of `share` of the view's width turns the camera, at zoom `zoom`.
double nudgeDeg(double share, double zoom) {
    return std::atan(share * kViewWidthPerRange / zoom) * 180 / std::numbers::pi;
}

}  // namespace

TEST_CASE("a nudge right turns the camera left by its share of the view") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 800, 0});
    Rig rig(traffic);
    Intent intent = intentFor("EZY41PR");
    intent.nudge = {0.25, 0};
    CHECK(rig.step(intent, kT0).aim.headingDeg == doctest::Approx(360 - nudgeDeg(0.25, 2.5)));
}

TEST_CASE("a nudge up turns the camera down by its share of the view") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 800, 0});
    Rig rig(traffic);
    Intent intent = intentFor("EZY41PR");
    intent.nudge = {0, 0.25};
    CHECK(rig.step(intent, kT0).aim.pitchDeg == doctest::Approx(-nudgeDeg(0.25, 2.5)).epsilon(0.001));
}

TEST_CASE("a nudge keeps its place on screen as the target comes closer") {
    testing::FakeTraffic traffic;
    traffic.place("UAE1CL", kTower, {0, 7500, 0});
    traffic.airframes["UAE1CL"] = {"A388", 80};
    Rig rig(traffic);
    Intent intent = intentFor("UAE1CL");
    intent.nudge = {0.25, 0};
    rig.step(intent, kT0);
    traffic.place("UAE1CL", kTower, {0, 600, 0});
    CHECK(rig.step(intent, kT0 + std::chrono::milliseconds(20)).aim.headingDeg ==
          doctest::Approx(360 - nudgeDeg(0.25, 2.5)));
}

TEST_CASE("a nudge is a share of the view at auto-zoom's zoom") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 800, 0});
    Rig rig(traffic);
    Intent intent = autoZoomFor("EZY41PR");
    intent.nudge = {0.25, 0};
    const Shot shot = rig.step(intent, kT0);
    CHECK(shot.aim.headingDeg == doctest::Approx(360 - nudgeDeg(0.25, shot.zoom)));
}

TEST_CASE("a nudge doesn't move the resting aim") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    Intent intent = intentFor(nullptr);
    intent.nudge = {0.5, 0.5};
    CHECK(rig.step(intent, kT0).aim.headingDeg == doctest::Approx(intentFor(nullptr).restingAim.headingDeg));
}

TEST_CASE("a nudge never tips the camera past straight down") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 1, -100});
    Rig rig(traffic);
    Intent intent = intentFor("EZY41PR");
    intent.nudge = {0, 1};
    CHECK(rig.step(intent, kT0).aim.pitchDeg == doctest::Approx(-90));
}

// --- The glide (issue #40)

namespace {

Intent restingAt(Aim aim) {
    Intent intent = intentFor(nullptr);
    intent.restingAim = aim;
    return intent;
}

}  // namespace

TEST_CASE("a new aim is approached, not jumped to") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({269, -5}), kT0);
    CHECK(rig.step(restingAt({289, -5}), kT0 + 100ms).aim.headingDeg ==
          doctest::Approx(269 + kPanAccelDegPerSecond2 * 0.1 * 0.1));
}

TEST_CASE("the aim turns no faster than the pan speed") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({0, 0}), kT0);
    const double before = runUntil(rig, restingAt({180, 0}), kT0, kT0 + 2s).aim.headingDeg;
    CHECK(rig.step(restingAt({180, 0}), kT0 + 2s + kFrame).aim.headingDeg - before ==
          doctest::Approx(kPanDegPerSecond * 0.01));
}

TEST_CASE("the aim settles on the one wanted") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({269, -5}), kT0);
    CHECK(runUntil(rig, restingAt({289, -5}), kT0, kT0 + 3s).aim.headingDeg == doctest::Approx(289));
}

TEST_CASE("the aim eases out without passing the one wanted") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({269, -5}), kT0);
    double most = 0;
    for (auto t = kT0 + kFrame; t <= kT0 + 3s; t += kFrame)
        most = std::max(most, rig.step(restingAt({289, -5}), t).aim.headingDeg);
    CHECK(most <= 289 + 1e-9);
}

TEST_CASE("the aim turns the short way past north") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({350, 0}), kT0);
    CHECK(rig.step(restingAt({10, 0}), kT0 + 100ms).aim.headingDeg > 350);
}

TEST_CASE("the pitch glides too") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({269, -5}), kT0);
    CHECK(rig.step(restingAt({269, 15}), kT0 + 100ms).aim.pitchDeg ==
          doctest::Approx(-5 + kPanAccelDegPerSecond2 * 0.1 * 0.1));
}

TEST_CASE("after a gap between frames the aim is set at once") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({269, -5}), kT0);
    CHECK(rig.step(restingAt({289, -5}), kT0 + kZoomEaseGap + 1ms).aim.headingDeg == doctest::Approx(289));
}

TEST_CASE("moving the camera cuts to the new aim") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({269, -5}), kT0);
    Intent moved = restingAt({289, -5});
    moved.camera = {51.2, -0.2, 106.1};
    CHECK(rig.step(moved, kT0 + 100ms).aim.headingDeg == doctest::Approx(289));
}

TEST_CASE("moving the camera cuts to the new zoom") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({269, -5}), kT0);
    Intent moved = restingAt({269, -5});
    moved.camera = {51.2, -0.2, 106.1};
    moved.zoom = 8;
    CHECK(rig.step(moved, kT0 + 100ms).zoom == doctest::Approx(8));
}

TEST_CASE("a new target is found zoomed out") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 2s).zoom == doctest::Approx(kFindZoom));
}

TEST_CASE("a new target is zoomed in on once found") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 8s).zoom == doctest::Approx(2.5));
}

TEST_CASE("the camera stays zoomed out until it is on the new target") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    // 90° at 30°/s takes over 3 s; the zoom reached the find zoom well before.
    CHECK(runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 3s).zoom == doctest::Approx(kFindZoom));
}

TEST_CASE("the first target is found zoomed out too") {
    testing::FakeTraffic traffic;
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(restingAt({90, 0}), kT0);
    CHECK(runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 2s).zoom == doctest::Approx(kFindZoom));
}

TEST_CASE("following the same target doesn't zoom out") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    traffic.place("EZY41PR", kTower, {1000, 50, 0});
    CHECK(runUntil(rig, intentFor("EZY41PR"), kT0, kT0 + 1s).zoom == doctest::Approx(2.5));
}

TEST_CASE("the aim slows down before it stops") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({0, 0}), kT0);
    double last = 0;
    double stepNear = 0;
    for (auto t = kT0 + kFrame; t <= kT0 + 3s; t += kFrame) {
        const double now = rig.step(restingAt({20, 0}), t).aim.headingDeg;
        if (20 - now < 1 && stepNear == 0) stepNear = now - last;
        last = now;
    }
    // At the full pan speed a frame's step is 0.3°.
    CHECK(stepNear < kPanDegPerSecond * 0.01 / 2);
}

TEST_CASE("the zoom changes no faster than the zoom rate") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {3200, 0, 0});
    Rig rig(traffic);
    rig.step(intentFor(nullptr), kT0);
    Intent wide = intentFor(nullptr);
    wide.zoom = 32;
    const double before = runUntil(rig, wide, kT0, kT0 + 1s).zoom;
    CHECK(rig.step(wide, kT0 + 1s + kFrame).zoom / before ==
          doctest::Approx(std::pow(kZoomRatePerSecond, 0.01)));
}

TEST_CASE("the zoom slows down before it stops") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(intentFor(nullptr), kT0);
    Intent wide = intentFor(nullptr);
    wide.zoom = 10;
    double last = 2.5;
    double ratioNear = 0;
    for (auto t = kT0 + kFrame; t <= kT0 + 5s; t += kFrame) {
        const double now = rig.step(wide, t).zoom;
        if (now > 9.5 && ratioNear == 0) ratioNear = now / last;
        last = now;
    }
    CHECK(ratioNear < std::pow(kZoomRatePerSecond, 0.01 / 2));
}

TEST_CASE("finding a new target, the camera pulls back before it swings") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 500ms).aim.headingDeg <=
          90 + kDriftDegPerSecond * 0.5);
}

TEST_CASE("finding a new target, the camera pushes in before the pan has settled") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    bool wide = false;
    double offWhenPushing = 0;
    for (auto t = kT0 + kFrame; t <= kT0 + 10s; t += kFrame) {
        const Shot shot = rig.step(intentFor("BAW31A"), t);
        if (shot.zoom <= kFindZoom) wide = true;
        if (wide && shot.zoom > kFindZoom) {
            offWhenPushing = 180 - shot.aim.headingDeg;
            break;
        }
    }
    CHECK(offWhenPushing > 1);
}

TEST_CASE("a new target is found at the view's own zoom when that is wider") {
    testing::FakeTraffic traffic;
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    Intent view = autoZoomFor(nullptr);
    view.zoom = 0.7;
    rig.step(view, kT0);
    Intent find = autoZoomFor("BAW31A");
    find.zoom = 0.7;
    CHECK(runUntil(rig, find, kT0, kT0 + 2s).zoom == doctest::Approx(0.7));
}

TEST_CASE("a new target already in view is panned to without pulling back") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, {1000, -50, 0});  // about 3° right of EZY41PR
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    double widest = 2.5;
    for (auto t = kT0 + kFrame; t <= kT0 + 3s; t += kFrame)
        widest = std::min(widest, rig.step(intentFor("BAW31A"), t).zoom);
    CHECK(widest == doctest::Approx(2.5));
}

TEST_CASE("a new target just out of view is found by pulling back until it is in view") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, {1000, -268, 0});  // about 15° right of EZY41PR
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    double widest = 2.5;
    for (auto t = kT0 + kFrame; t <= kT0 + 3s; t += kFrame)
        widest = std::min(widest, rig.step(intentFor("BAW31A"), t).zoom);
    const double degrees = std::atan2(268.0, 1000.0) * 180 / std::numbers::pi;
    CHECK(widest == doctest::Approx(kViewWidthPerRange /
                                    (2 * std::tan(degrees / kFindInViewShare * std::numbers::pi / 180))));
}

TEST_CASE("a new target behind the camera is found at the widest") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, {-866, -500, 0});  // about 150° round from EZY41PR
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    CHECK(runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 3s).zoom == doctest::Approx(kFindZoom));
}

TEST_CASE("a target not found yet stops the pan gently") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({0, 0}), kT0);
    runUntil(rig, restingAt({180, 0}), kT0, kT0 + 2s);  // at full pan speed by now
    Intent unfound = intentFor("EZY41PY");
    unfound.restingAim = {180, 0};
    const double before = rig.step(unfound, kT0 + 2s + kFrame).aim.headingDeg;
    // Braking at kPanAccelDegPerSecond2, the next frame still turns nearly at full speed.
    CHECK(rig.step(unfound, kT0 + 2s + 2 * kFrame).aim.headingDeg - before > kPanDegPerSecond * 0.01 * 0.9);
}

TEST_CASE("a target not found yet stops the pan where braking takes it") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(restingAt({0, 0}), kT0);
    const double at = runUntil(rig, restingAt({180, 0}), kT0, kT0 + 2s).aim.headingDeg;
    Intent unfound = intentFor("EZY41PY");
    unfound.restingAim = {180, 0};
    const double braking = kPanDegPerSecond * kPanDegPerSecond / kPanAccelDegPerSecond2 / 2;
    CHECK(runUntil(rig, unfound, kT0 + 2s, kT0 + 5s).aim.headingDeg ==
          doctest::Approx(at + braking).epsilon(0.01));
}

TEST_CASE("a far target found late is still found by pulling back") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 1s);
    traffic.place("BAW31A", kTower, kSouth);
    CHECK(runUntil(rig, intentFor("BAW31A"), kT0 + 1s, kT0 + 3s).zoom == doctest::Approx(kFindZoom));
}

TEST_CASE("switching mid-find to a target not found yet stops the pull back") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 300ms);
    double widest = 2.5;
    for (auto t = kT0 + 300ms + kFrame; t <= kT0 + 3s; t += kFrame)
        widest = std::min(widest, rig.step(intentFor("EZY41PY"), t).zoom);
    CHECK(widest > 1.5);
}

TEST_CASE("each target not found yet stops the camera where it is then") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    rig.step(intentFor("EZY41PR"), kT0);
    runUntil(rig, intentFor("BAW31A"), kT0, kT0 + 1s);
    traffic.place("BAW31A", kTower, kSouth);
    runUntil(rig, intentFor("BAW31A"), kT0 + 1s, kT0 + 10s);
    CHECK(runUntil(rig, intentFor("EZY41PY"), kT0 + 10s, kT0 + 12s).aim.headingDeg == doctest::Approx(180));
}

TEST_CASE("a target not found yet stops the zoom where braking takes it") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(intentFor(nullptr), kT0);
    Intent closer = intentFor(nullptr);
    closer.zoom = 32;
    const double at = runUntil(rig, closer, kT0, kT0 + 1s).zoom;  // at the full zoom rate by now
    Intent unfound = intentFor("EZY41PY");
    unfound.zoom = 32;
    const double rate = std::log(kZoomRatePerSecond);
    const double braking = std::exp(rate * rate / (rate / kSpeedUpSeconds) / 2);
    CHECK(runUntil(rig, unfound, kT0 + 1s, kT0 + 4s).zoom == doctest::Approx(at * braking).epsilon(0.02));
}

// --- Where the target is in the view, for the label (ADR 0015)

TEST_CASE("a settled target is seen at its nudge") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {300, 800, 0});
    Rig rig(traffic);
    Intent intent = intentFor("EZY41PR");
    intent.nudge = {0.25, -0.1};
    const auto seen = settled(rig, intent).seenAt.value();
    CHECK(seen.rightShare == doctest::Approx(0.25).epsilon(0.02));
    CHECK(seen.upShare == doctest::Approx(-0.1).epsilon(0.05));
}

TEST_CASE("a new target isn't seen until the camera has settled on it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 1000, 0});
    traffic.place("BAW31A", kTower, {5000, 3000, 200});
    Rig rig(traffic);
    const auto zoomed = [](const char* callsign) {
        Intent intent = intentFor(callsign);
        intent.autoZoom = kAutoZoomShare;
        return intent;
    };
    settled(rig, zoomed("EZY41PR"));
    std::optional<double> seenAfter;
    std::optional<Nudge> last;
    for (auto t = kT0 + 10s + kFrame; t < kT0 + 25s; t += kFrame) {
        const Shot shot = rig.step(zoomed("BAW31A"), t);
        if (seenAfter) {
            // Once back, it stays, and doesn't jump.
            REQUIRE(shot.seenAt.has_value());
            CHECK(std::abs(shot.seenAt->rightShare - last->rightShare) < 0.01);
        } else if (shot.seenAt) {
            seenAfter = std::chrono::duration<double>(t - kT0 - 10s).count();
            CHECK(std::abs(shot.seenAt->rightShare) < kSettledShare);
        }
        last = shot.seenAt;
    }
    CHECK(seenAfter.value() > 1);
    CHECK(seenAfter.value() < 7);
}

TEST_CASE("a new target isn't seen before the camera has pushed in on it") {
    // Small swings to large ones, near and far: some come to rest just as the push-in starts.
    for (int degrees = 5; degrees <= 175; degrees += 5) {
        for (const double rangeM : {600.0, 2000.0, 6000.0}) {
            CAPTURE(degrees);
            CAPTURE(rangeM);
            testing::FakeTraffic traffic;
            const double angle = degrees * std::numbers::pi / 180;
            traffic.place("EZY41PR", kTower, {0, 1500, 0});
            traffic.place("BAW31A", kTower, {rangeM * std::sin(angle), rangeM * std::cos(angle), 100});
            Rig rig(traffic);
            Intent intent = intentFor("EZY41PR");
            intent.autoZoom = kAutoZoomShare;
            settled(rig, intent);
            intent.target = Callsign::parse("BAW31A");
            std::optional<double> zoomSeen;
            double zoom = 0;
            for (auto t = kT0 + 10s + kFrame; t < kT0 + 25s; t += kFrame) {
                const Shot shot = rig.step(intent, t);
                if (shot.seenAt && !zoomSeen) zoomSeen = shot.zoom;
                zoom = shot.zoom;
            }
            CHECK(zoomSeen.value() == doctest::Approx(zoom).epsilon(0.11));
        }
    }
}

TEST_CASE("a fast target close by is seen once the camera keeps up with it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 1000, 0});
    Rig rig(traffic);
    settled(rig, intentFor("EZY41PR"));
    Intent intent = intentFor("BAW31A");
    intent.autoZoom = kAutoZoomShare;
    std::optional<double> seenAfter;
    for (auto t = kT0 + 10s + kFrame; t < kT0 + 22s; t += kFrame) {
        const double s = std::chrono::duration<double>(t - kT0 - 10s).count();
        // 130 m/s past the camera, 700 m away.
        traffic.place("BAW31A", kTower, {130 * (s - 6), 700, 100});
        if (rig.step(intent, t).seenAt && !seenAfter) seenAfter = s;
    }
    CHECK(seenAfter.value() < 6);
}

TEST_CASE("a settled target stays seen while a look key moves it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 1000, 0});
    Rig rig(traffic);
    settled(rig, intentFor("EZY41PR"));
    Intent intent = intentFor("EZY41PR");
    intent.nudge = {0.4, 0};
    const auto seen = rig.step(intent, kT0 + 10s + kFrame).seenAt;
    CHECK(seen.value().rightShare < 0.1);
}

TEST_CASE("a target behind the camera isn't seen") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 1000, 0});
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    settled(rig, intentFor("EZY41PR"));
    CHECK_FALSE(rig.step(intentFor("BAW31A"), kT0 + 10s + kFrame).seenAt.has_value());
}

TEST_CASE("no target is seen without one") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    CHECK_FALSE(rig.step(intentFor(nullptr), kT0).seenAt.has_value());
}

TEST_CASE("the camera has settled on its view without a target, and again after one is dropped") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {5000, -3000, 0});
    Rig rig(traffic);
    Intent rest = intentFor("EZY41PR");
    rest.target.reset();
    CHECK(rig.step(rest, kT0).settled);
    auto t = kT0 + kFrame;
    CHECK_FALSE(rig.step(intentFor("EZY41PR"), t).settled);
    for (; t < kT0 + 15s; t += kFrame) rig.step(intentFor("EZY41PR"), t);
    CHECK_FALSE(rig.step(rest, t).settled);
    bool settledAgain = false;
    for (; t < kT0 + 30s; t += kFrame) settledAgain = rig.step(rest, t).settled;
    CHECK(settledAgain);
}
TEST_CASE("the camera hasn't settled while the sim looks for a new target, unless it doesn't find it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {0, 1000, 0});
    Rig rig(traffic);
    settled(rig, intentFor("EZY41PR"));
    const auto start = kT0 + 10s + kFrame;
    for (auto t = start; t < start + kFindWait; t += kFrame)
        REQUIRE_FALSE(rig.step(intentFor("BAW31A"), t).settled);
    CHECK(rig.step(intentFor("BAW31A"), start + kFindWait + kFrame).settled);
    // Found after all: it sets off again.
    traffic.place("BAW31A", kTower, {5000, -3000, 0});
    CHECK_FALSE(rig.step(intentFor("BAW31A"), start + kFindWait + 2 * kFrame).settled);
}

// --- Cutting to a new target (`cinematic off`)

namespace {

Intent cutting(const char* callsign) {
    Intent intent = autoZoomFor(callsign);
    intent.cutToTarget = true;
    return intent;
}

}  // namespace

TEST_CASE("the camera cuts to a new target, aim and zoom together") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, {0, -2000, 0});
    Rig rig(traffic);
    settled(rig, cutting("EZY41PR"));
    const Shot shot = rig.step(cutting("BAW31A"), kT0 + 10s + kFrame);
    CHECK(shot.aim.headingDeg == doctest::Approx(180));
    CHECK(shot.zoom == doctest::Approx(kAutoZoomShare * kViewWidthPerRange * 2000 / kDefaultSpanM));
}

TEST_CASE("the camera cuts back to its resting aim") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    settled(rig, cutting("EZY41PR"));
    const Shot shot = rig.step(cutting(nullptr), kT0 + 10s + kFrame);
    CHECK(shot.aim.headingDeg == doctest::Approx(269));
    CHECK(shot.zoom == doctest::Approx(2.5));
}

TEST_CASE("the camera holds until the sim finds the new target, then cuts to it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    settled(rig, cutting("EZY41PR"));
    // Longer than the camera waits before it counts as settled.
    const auto found = kT0 + 10s + kFindWait + 1s;
    CHECK(runUntil(rig, cutting("BAW31A"), kT0 + 10s, found).aim.headingDeg == doctest::Approx(90));
    traffic.place("BAW31A", kTower, kSouth);
    CHECK(rig.step(cutting("BAW31A"), found + kFrame).aim.headingDeg == doctest::Approx(180));
}

TEST_CASE("taken before the sim has the target, the camera cuts to it once found") {
    testing::FakeTraffic traffic;
    Rig rig(traffic);
    rig.step(cutting("BAW31A"), kT0);
    runUntil(rig, cutting("BAW31A"), kT0, kT0 + 1s);
    traffic.place("BAW31A", kTower, kSouth);
    CHECK(rig.step(cutting("BAW31A"), kT0 + 1s + kFrame).aim.headingDeg == doctest::Approx(180));
}

TEST_CASE("asking to cut during a swing ends it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    settled(rig, autoZoomFor("EZY41PR"));
    REQUIRE(runUntil(rig, autoZoomFor("BAW31A"), kT0 + 10s, kT0 + 11s).aim.headingDeg < 170);
    CHECK(rig.step(cutting("BAW31A"), kT0 + 11s + kFrame).aim.headingDeg == doctest::Approx(180));
}

TEST_CASE("after a cut the target is seen soon, but not at once") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    settled(rig, cutting("EZY41PR"));
    const auto start = kT0 + 10s + kFrame;
    CHECK_FALSE(rig.step(cutting("BAW31A"), start).seenAt.has_value());
    CHECK_FALSE(runUntil(rig, cutting("BAW31A"), start, start + kCutWait - kFrame).seenAt.has_value());
    CHECK(runUntil(rig, cutting("BAW31A"), start + kCutWait - kFrame, start + kCutWait + 50ms).seenAt);
}

TEST_CASE("look keys still glide when new targets are cut to") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    Rig rig(traffic);
    settled(rig, cutting("EZY41PR"));
    Intent intent = cutting("EZY41PR");
    intent.nudge = {0.4, 0};
    CHECK(rig.step(intent, kT0 + 10s + kFrame).seenAt.value().rightShare < 0.1);
}

// --- The pan's speed (`cinematic <deg/s>`)

namespace {

Intent panningAt(double degPerSecond, const char* callsign) {
    Intent intent = autoZoomFor(callsign);
    intent.panDegPerSecond = degPerSecond;
    return intent;
}

// How long the camera takes to settle on a target 90 degrees round, and the fastest it turns.
struct Swing {
    double seconds;
    double fastest;
};

Swing swingAt(double degPerSecond) {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    settled(rig, panningAt(degPerSecond, "EZY41PR"));
    double last = 90, fastest = 0;
    for (auto t = kT0 + 10s + kFrame; t <= kT0 + 60s; t += kFrame) {
        const Shot shot = rig.step(panningAt(degPerSecond, "BAW31A"), t);
        fastest = std::max(fastest, (shot.aim.headingDeg - last) / 0.01);
        last = shot.aim.headingDeg;
        if (shot.settled) return {std::chrono::duration<double>(t - kT0 - 10s).count(), fastest};
    }
    return {60, fastest};
}

}  // namespace

TEST_CASE("the camera swings to a new target no faster than the intent's pan speed, and reaches it") {
    for (const double speed : {10.0, 30.0, 60.0, 120.0}) {
        CAPTURE(speed);
        CHECK(swingAt(speed).fastest == doctest::Approx(speed));
    }
}

TEST_CASE("a faster pan gets to a new target sooner, a slower one later") {
    CHECK(swingAt(60).seconds < 0.7 * swingAt(30).seconds);
    CHECK(swingAt(15).seconds > 1.4 * swingAt(30).seconds);
}

TEST_CASE("a pan speed beyond the limits is held to them") {
    CHECK(swingAt(1000).fastest == doctest::Approx(kFastestPanDegPerSecond));
    CHECK(swingAt(0).fastest == doctest::Approx(kSlowestPanDegPerSecond));
}

TEST_CASE("a fast pan slows down without passing the target") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, kEast);
    traffic.place("BAW31A", kTower, kSouth);
    Rig rig(traffic);
    settled(rig, panningAt(120, "EZY41PR"));
    double most = 0;
    for (auto t = kT0 + 10s + 33ms; t <= kT0 + 20s; t += 33ms)
        most = std::max(most, rig.step(panningAt(120, "BAW31A"), t).aim.headingDeg);
    CHECK(most == doctest::Approx(180));
}

TEST_CASE("a slow pan still catches an aircraft that crosses the view faster, and keeps up with it") {
    testing::FakeTraffic traffic;
    traffic.place("EZY41PR", kTower, {-1000, 0, 0});
    // 15 degrees a second round the camera, for 20 s.
    const auto place = [&](double seconds) {
        const double angle = 15 * seconds * std::numbers::pi / 180;
        traffic.place("BAW31A", kTower, {500 * std::sin(angle), 500 * std::cos(angle), 0});
    };
    Rig rig(traffic);
    settled(rig, panningAt(10, "EZY41PR"));
    Shot shot{};
    for (int i = 1; i <= 2000; ++i) {
        place(i * 0.01);
        shot = rig.step(panningAt(10, "BAW31A"), kT0 + 10s + i * kFrame);
    }
    CHECK(std::abs(std::remainder(shot.aim.headingDeg - 15 * 20.0, 360.0)) < 3);
}
