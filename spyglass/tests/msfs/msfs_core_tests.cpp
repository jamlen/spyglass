// MSFS's side of the app (ADR 0008 rule 4): the camera calls, the poses and the reports.
#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <numbers>

#include "spyglass/msfs/msfs_core.h"

using namespace spyglass;
using namespace std::chrono_literals;
using msfs::CameraCall;
using own = session::ownership::CameraAvailability;

namespace {

const msfs::Clock::time_point kT0 = msfs::Clock::time_point{} + 1h;
const protocol::View kTowerView{106.1, 269, 51.154355, -0.183988, -5, 2};
const protocol::View kSimView{120, 90, 51.15, -0.19, 0, 1};
const rig::GeoPoint kNearby{51.16, -0.18, 300};
// A heading MSFS couldn't give, so the aim is the position itself.
const double kNoHeading = std::numeric_limits<double>::quiet_NaN();

rig::Callsign cs(const char* raw) { return *rig::Callsign::parse(raw); }

protocol::Intent intent(bool hold, std::int64_t acquireId = 1,
                        std::optional<protocol::View> view = kTowerView,
                        std::optional<std::string> target = std::nullopt, std::int64_t seq = 1) {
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

// A core holding the camera at the tower view.
struct Held {
    msfs::Traffic traffic;
    msfs::Core core{traffic};
    Held() {
        core.received(intent(true));
        core.status(own::Acquired);
    }
};

}  // namespace

// --- Converting to and from SimConnect's camera

TEST_CASE("zoom 1 is the normal field of view") { CHECK(msfs::fovFor(1) == doctest::Approx(0.8)); }

TEST_CASE("zoom 2 halves the field of view") { CHECK(msfs::fovFor(2) == doctest::Approx(0.4)); }

TEST_CASE("a huge zoom is held at the narrowest field of view") {
    CHECK(msfs::fovFor(1000) == msfs::kMinFovRad);
}

TEST_CASE("a tiny zoom is held at the widest field of view") {
    CHECK(msfs::fovFor(0.01) == msfs::kMaxFovRad);
}

TEST_CASE("auto-zoom's limit is within MSFS's narrowest field of view") {
    CHECK(msfs::fovFor(rig::kMaxAutoZoom) == doctest::Approx(msfs::kNormalFovRad / rig::kMaxAutoZoom));
}

// MSFS's Fov is vertical (seen in the PC test of #34), so a 16:10 view is 1.6 times as wide.
TEST_CASE("auto-zoom frames a 40 m wingspan across about 45% of a 16:10 view") {
    const double distanceM = 500;
    const double zoom = (rig::kAutoZoomShare * rig::kViewWidthPerRange) * distanceM / rig::kDefaultSpanM;
    const double viewWidthRad = msfs::fovFor(zoom) * 1.6;
    CHECK(40 / distanceM / viewWidthRad == doctest::Approx(0.45).epsilon(0.05));
}

TEST_CASE("half the normal field of view is zoom 2") { CHECK(msfs::zoomFor(0.4) == doctest::Approx(2)); }

TEST_CASE("the readback's heading is in its bank field") {
    CHECK(msfs::readbackView({51, 0, 100}, 0, 270, 0.8).headingDeg == doctest::Approx(270));
}

TEST_CASE("the readback's pitch is positive down") {
    CHECK(msfs::readbackView({51, 0, 100}, 10, 0, 0.8).pitchDeg == doctest::Approx(-10));
}

TEST_CASE("the readback's field of view is its zoom") {
    CHECK(msfs::readbackView({51, 0, 100}, 0, 0, 0.4).zoom == doctest::Approx(2));
}

TEST_CASE("a negative readback heading is wrapped") {
    CHECK(msfs::readbackView({51, 0, 100}, 0, -90, 0.8).headingDeg == doctest::Approx(270));
}

TEST_CASE("an ATC ID names its callsign") { CHECK(msfs::atcIdMatches("BAW752", cs("BAW752"))); }

TEST_CASE("an ATC ID is matched whatever its case and spacing") {
    CHECK(msfs::atcIdMatches(" baw-752 ", cs("BAW752")));
}

TEST_CASE("a different ATC ID doesn't match") { CHECK_FALSE(msfs::atcIdMatches("DLH595", cs("BAW752"))); }

TEST_CASE("a longer ATC ID doesn't match") { CHECK_FALSE(msfs::atcIdMatches("BAW7521", cs("BAW752"))); }

// --- Traffic

TEST_CASE("an aircraft not listed yet has no position") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    CHECK_FALSE(t.position(cs("BAW752")).has_value());
}

TEST_CASE("a listed target has its position") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    CHECK(t.position(cs("BAW752"))->latDeg == doctest::Approx(51.16));
}

TEST_CASE("a listed aircraft that isn't the target is not followed") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "DLH595", kNearby, 0, "", kNoHeading);
    CHECK_FALSE(t.followed().has_value());
}

TEST_CASE("the listed target is followed by its object id") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    CHECK(t.followed() == 7u);
}

TEST_CASE("the followed aircraft's frames move it") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.moved(7, {51.17, -0.18, 400}, kNoHeading);
    CHECK(t.position(cs("BAW752"))->latDeg == doctest::Approx(51.17));
}

TEST_CASE("another object's frames don't move the target") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.moved(8, {51.17, -0.18, 400}, kNoHeading);
    CHECK(t.position(cs("BAW752"))->latDeg == doctest::Approx(51.16));
}

TEST_CASE("a target with no update for a while is gone") {
    msfs::Traffic t;
    t.at(kT0);
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.at(kT0 + msfs::kTargetStale + 1ms);
    CHECK_FALSE(t.position(cs("BAW752")).has_value());
}

TEST_CASE("a frame keeps the target fresh") {
    msfs::Traffic t;
    t.at(kT0);
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.at(kT0 + msfs::kTargetStale);
    t.moved(7, kNearby, kNoHeading);
    t.at(kT0 + msfs::kTargetStale + 1s);
    CHECK(t.position(cs("BAW752")).has_value());
}

TEST_CASE("a target updated within the limit is still there") {
    msfs::Traffic t;
    t.at(kT0);
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.at(kT0 + msfs::kTargetStale);
    CHECK(t.position(cs("BAW752")).has_value());
}

TEST_CASE("another target drops the aircraft followed") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.want(cs("DLH595"));
    CHECK_FALSE(t.followed().has_value());
}

TEST_CASE("wanting the same target keeps following it") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.want(cs("BAW752"));
    CHECK(t.followed() == 7u);
}

TEST_CASE("only the wanted callsign has a position") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    CHECK_FALSE(t.position(cs("DLH595")).has_value());
}

TEST_CASE("forgetting the aircraft found stops following it") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.forget();
    CHECK_FALSE(t.followed().has_value());
}

TEST_CASE("forgetting the aircraft found looks for it again at once") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    t.scanDue();
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.forget();
    CHECK(t.scanDue());
}

TEST_CASE("a scan is due for a target not found") {
    msfs::Traffic t;
    t.want(cs("BAW752"));
    CHECK(t.scanDue());
}

TEST_CASE("a scan isn't due again straight away") {
    msfs::Traffic t;
    t.at(kT0);
    t.want(cs("BAW752"));
    t.scanDue();
    CHECK_FALSE(t.scanDue());
}

TEST_CASE("a scan is due again after the interval") {
    msfs::Traffic t;
    t.at(kT0);
    t.want(cs("BAW752"));
    t.scanDue();
    t.at(kT0 + msfs::kScanEvery);
    CHECK(t.scanDue());
}

TEST_CASE("no scan without a target") {
    msfs::Traffic t;
    CHECK_FALSE(t.scanDue());
}

TEST_CASE("no scan while the target is followed") {
    msfs::Traffic t;
    t.at(kT0);
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    CHECK_FALSE(t.scanDue());
}

TEST_CASE("a scan is due when the followed target goes stale") {
    msfs::Traffic t;
    t.at(kT0);
    t.want(cs("BAW752"));
    t.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    t.at(kT0 + msfs::kTargetStale + 1ms);
    CHECK(t.scanDue());
}

// --- Taking and giving back the camera

TEST_CASE("a hold acquires the camera") {
    msfs::Traffic t;
    msfs::Core c(t);
    CHECK(c.received(intent(true)) == CameraCall::Acquire);
}

TEST_CASE("a resent hold doesn't acquire again") {
    msfs::Traffic t;
    msfs::Core c(t);
    c.received(intent(true));
    CHECK_FALSE(c.received(intent(true)).has_value());
}

TEST_CASE("a hold without a view waits for MSFS's view") {
    msfs::Traffic t;
    msfs::Core c(t);
    CHECK_FALSE(c.received(intent(true, 1, std::nullopt)).has_value());
}

TEST_CASE("a hold without a view acquires once MSFS's view is known") {
    msfs::Traffic t;
    msfs::Core c(t);
    c.simView(kSimView);
    CHECK(c.received(intent(true, 1, std::nullopt)) == CameraCall::Acquire);
}

TEST_CASE("a hold without a view holds MSFS's view") {
    msfs::Traffic t;
    msfs::Core c(t);
    c.simView(kSimView);
    c.received(intent(true, 1, std::nullopt));
    c.status(own::Acquired);
    CHECK(c.frame(kT0)->camera.latDeg == doctest::Approx(51.15));
}

TEST_CASE("no hold releases a held camera") {
    Held h;
    CHECK(h.core.received(intent(false)) == CameraCall::Release);
}

TEST_CASE("no hold without the camera does nothing") {
    msfs::Traffic t;
    msfs::Core c(t);
    CHECK_FALSE(c.received(intent(false)).has_value());
}

TEST_CASE("a new acquire id after a loss acquires again") {
    Held h;
    h.core.status(own::AcquiredByOther);
    CHECK(h.core.received(intent(true, 2)) == CameraCall::Acquire);
}

TEST_CASE("a camera lost is not acquired again for the same acquire") {
    Held h;
    h.core.status(own::AcquiredByOther);
    CHECK_FALSE(h.core.received(intent(true)).has_value());
}

TEST_CASE("closing releases a held camera") {
    Held h;
    CHECK(h.core.disable() == CameraCall::Release);
}

TEST_CASE("closing without the camera does nothing") {
    msfs::Traffic t;
    msfs::Core c(t);
    CHECK_FALSE(c.disable().has_value());
}

// --- Poses

TEST_CASE("no pose before MSFS confirms the camera") {
    msfs::Traffic t;
    msfs::Core c(t);
    c.received(intent(true));
    CHECK_FALSE(c.frame(kT0).has_value());
}

TEST_CASE("a held camera sits at the intent's view") {
    Held h;
    CHECK(h.core.frame(kT0)->camera.lonDeg == doctest::Approx(-0.183988));
}

TEST_CASE("a held camera without a target looks along the view's aim") {
    Held h;
    CHECK(h.core.frame(kT0)->aim.headingDeg == doctest::Approx(269));
}

TEST_CASE("a held camera has the view's zoom") {
    Held h;
    CHECK(h.core.frame(kT0)->zoom == doctest::Approx(2));
}

TEST_CASE("a held camera with auto-zoom zooms with the target's distance") {
    Held h;
    protocol::Intent zoomed = intent(true, 1, kTowerView, "BAW752", 2);
    zoomed.autoZoom = rig::kAutoZoomShare;
    h.core.received(zoomed);
    h.traffic.listed(7, "BAW752", rig::fromEnu({51.154355, -0.183988, 106.1}, {0, 800, 0}), 0, "",
                     kNoHeading);
    CHECK(h.core.frame(kT0)->zoom ==
          doctest::Approx((rig::kAutoZoomShare * rig::kViewWidthPerRange) * 800 / rig::kDefaultSpanM)
              .epsilon(0.001));
}

TEST_CASE("the report says where the camera looks, and how wide: at its aircraft, not along its view") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", rig::fromEnu({51.154355, -0.183988, 106.1}, {0, 800, 0}), 0, "",
                     kNoHeading);
    const auto pose = h.core.frame(kT0).value();
    const auto gaze = h.core.report().gaze.value();
    CHECK(gaze.headingDeg == pose.aim.headingDeg);
    CHECK(std::remainder(gaze.headingDeg, 360) == doctest::Approx(0).epsilon(0.001));
    CHECK(gaze.widthDeg > 0);
    CHECK(gaze.widthDeg < rig::viewWidthDeg(msfs::viewWidthPerRangeAt(1), 1) / 1.5);
}

TEST_CASE("a held camera gets a pose every frame") {
    Held h;
    h.core.frame(kT0);
    CHECK(h.core.frame(kT0 + 1ms).has_value());
}

TEST_CASE("a new view in the intent moves the camera") {
    Held h;
    h.core.received(intent(true, 1, kSimView, std::nullopt, 2));
    CHECK(h.core.frame(kT0)->camera.latDeg == doctest::Approx(51.15));
}

TEST_CASE("a held camera aims at a listed target") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", {51.154355, -0.17, 106.1}, 0, "", kNoHeading);
    CHECK(h.core.frame(kT0)->aim.headingDeg == doctest::Approx(90).epsilon(0.01));
}

TEST_CASE("an interrupted camera gets one probe pose") {
    Held h;
    h.core.rejected(kT0);
    CHECK(h.core.frame(kT0).has_value());
}

TEST_CASE("an interrupted camera gets no pose between probes") {
    Held h;
    h.core.rejected(kT0);
    h.core.frame(kT0);
    CHECK_FALSE(h.core.frame(kT0 + session::ownership::kProbeInterval - 1ms).has_value());
}

TEST_CASE("an interrupted camera gets the next probe after the interval") {
    Held h;
    h.core.rejected(kT0);
    h.core.frame(kT0);
    CHECK(h.core.frame(kT0 + session::ownership::kProbeInterval).has_value());
}

TEST_CASE("a quiet spell ends the interruption") {
    Held h;
    h.core.rejected(kT0);
    h.core.frame(kT0);
    h.core.tick(kT0 + session::ownership::kQuietSpell);
    CHECK(h.core.frame(kT0 + session::ownership::kQuietSpell + 1ms).has_value());
}

TEST_CASE("a camera interrupted again after a re-acquire is probed at once") {
    Held h;
    h.core.rejected(kT0);
    h.core.frame(kT0);
    h.core.status(own::UserDisabled);
    h.core.received(intent(true, 2));
    h.core.status(own::Acquired);
    h.core.rejected(kT0 + 100ms);
    CHECK(h.core.frame(kT0 + 100ms).has_value());
}

TEST_CASE("a lost camera gets no pose") {
    Held h;
    h.core.status(own::UserDisabled);
    CHECK_FALSE(h.core.frame(kT0).has_value());
}

// --- Reports

TEST_CASE("a held camera is reported acquired") {
    Held h;
    CHECK(h.core.report().camera == sim::Camera::Acquired);
}

TEST_CASE("a camera asked for is not reported acquired yet") {
    msfs::Traffic t;
    msfs::Core c(t);
    c.received(intent(true));
    CHECK(c.report().camera == sim::Camera::NotAcquired);
}

TEST_CASE("an interrupted camera is still reported acquired") {
    Held h;
    h.core.rejected(kT0);
    CHECK(h.core.report().camera == sim::Camera::Acquired);
}

TEST_CASE("a camera taken by another add-on is reported so") {
    Held h;
    h.core.status(own::AcquiredByOther);
    CHECK(h.core.report().camera == sim::Camera::AcquiredByOther);
}

TEST_CASE("add-on cameras switched off are reported so") {
    Held h;
    h.core.status(own::UserDisabled);
    CHECK(h.core.report().camera == sim::Camera::UserDisabled);
}

TEST_CASE("the report names the acquire served") {
    msfs::Traffic t;
    msfs::Core c(t);
    c.received(intent(true, 4));
    CHECK(c.report().acquireId == 4);
}

TEST_CASE("the report names the intent's acquire before any is served") {
    msfs::Traffic t;
    msfs::Core c(t);
    c.received(intent(false, 3));
    CHECK(c.report().acquireId == 3);
}

TEST_CASE("a loss is reported for the acquire lost, not one still waiting") {
    Held h;
    h.core.status(own::AcquiredByOther);
    h.core.received(intent(true, 2, std::nullopt));
    CHECK(h.core.report().acquireId == 1);
}

TEST_CASE("the report says which intent was applied") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, std::nullopt, 9));
    CHECK(h.core.report().appliedSeq == 9);
}

TEST_CASE("the report carries MSFS's view") {
    msfs::Traffic traffic;
    msfs::Core core{traffic};
    core.simView(kSimView);
    CHECK(core.report().view->latDeg == doctest::Approx(51.15));
}

TEST_CASE("while held, the report carries the view held, not MSFS's zoomed camera") {
    Held h;
    protocol::View zoomed = kSimView;
    zoomed.zoom = 32;
    h.core.simView(zoomed);
    CHECK(h.core.report().view->zoom == kTowerView.zoom);
}

TEST_CASE("the report carries the last rejection") {
    Held h;
    h.core.rejected(kT0);
    CHECK(h.core.report().lastRejection == kT0);
}

TEST_CASE("the report says the target is followed") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    h.core.frame(kT0);
    CHECK(h.core.report().target->state == protocol::TargetState::TRACKING);
}

TEST_CASE("the report carries the zoom the camera showed the target at") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    const double shown = h.core.frame(kT0)->zoom;
    CHECK(h.core.report().target->zoom == shown);
}

TEST_CASE("the report says a target isn't in MSFS") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.core.frame(kT0);
    CHECK(h.core.report().target->state == protocol::TargetState::NOT_FOUND);
}

TEST_CASE("a target that stops updating is reported missing") {
    Held h;
    h.core.tick(kT0);
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    h.core.tick(kT0 + msfs::kTargetStale + 1ms);
    h.core.frame(kT0 + msfs::kTargetStale + 1ms);
    CHECK(h.core.report().target->state == protocol::TargetState::NOT_FOUND);
}

TEST_CASE("a new target isn't reported with the old one's state") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    h.core.frame(kT0);
    h.core.received(intent(true, 1, kTowerView, "DLH595", 3));
    CHECK_FALSE(h.core.report().target.has_value());
}

TEST_CASE("the report has no target without one") {
    Held h;
    h.core.frame(kT0);
    CHECK_FALSE(h.core.report().target.has_value());
}

// --- Connecting

TEST_CASE("an acquire received before MSFS connects is made once it connects") {
    msfs::Traffic traffic;
    msfs::Core core{traffic};
    core.received(intent(true));
    CHECK(core.connected() == CameraCall::Acquire);
}

TEST_CASE("connecting with no intent makes no call") {
    msfs::Traffic traffic;
    msfs::Core core{traffic};
    CHECK(core.connected() == std::nullopt);
}

TEST_CASE("connecting while held asks for the camera again") {
    Held h;
    CHECK(h.core.connected() == CameraCall::Acquire);
}

TEST_CASE("connecting while held no longer reports the camera held") {
    Held h;
    h.core.connected();
    CHECK(h.core.report().camera == sim::Camera::NotAcquired);
}

TEST_CASE("connecting forgets MSFS's old view") {
    Held h;
    h.core.simView(kSimView);
    h.core.connected();
    CHECK_FALSE(h.core.report().view.has_value());
}

TEST_CASE("a hold without a view waits for MSFS's view after connecting") {
    msfs::Traffic traffic;
    msfs::Core core{traffic};
    core.simView(kSimView);
    core.received(intent(true, 1, std::nullopt));
    CHECK(core.connected() == std::nullopt);
}

TEST_CASE("connecting forgets the last rejection") {
    Held h;
    h.core.rejected(kT0);
    h.core.received(intent(false));
    h.core.connected();
    CHECK_FALSE(h.core.report().lastRejection.has_value());
}

TEST_CASE("connecting forgets the target's last state") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    h.core.frame(kT0);
    h.core.connected();
    CHECK_FALSE(h.core.report().target.has_value());
}

TEST_CASE("connecting forgets the aircraft found") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "BAW752", 2));
    h.traffic.listed(7, "BAW752", kNearby, 0, "", kNoHeading);
    h.core.connected();
    CHECK_FALSE(h.traffic.followed().has_value());
}

// --- Rejections and later acquires

TEST_CASE("a new acquire doesn't carry an earlier acquire's rejection") {
    Held h;
    h.core.rejected(kT0);
    h.core.received(intent(false));
    h.core.received(intent(true, 2));
    CHECK_FALSE(h.core.report().lastRejection.has_value());
}

// --- Aim point

TEST_CASE("the aim is ahead of a found target along its heading") {
    msfs::Traffic t;
    t.want(cs("BAW468"));
    t.listed(7, "BAW468", kNearby, 60, "", 90);
    CHECK(rig::toEnu(kNearby, *t.position(cs("BAW468"))).eastM == doctest::Approx(rig::kAimForwardSpan * 60));
}

TEST_CASE("the aim follows the target's heading as it moves") {
    msfs::Traffic t;
    t.want(cs("BAW468"));
    t.listed(7, "BAW468", kNearby, 60, "", 90);
    t.moved(7, kNearby, 0);
    CHECK(rig::toEnu(kNearby, *t.position(cs("BAW468"))).northM ==
          doctest::Approx(rig::kAimForwardSpan * 60));
}

TEST_CASE("the aim isn't raised in MSFS") {
    msfs::Traffic t;
    t.want(cs("BAW468"));
    t.listed(7, "BAW468", kNearby, 60, "", 90);
    CHECK(rig::toEnu(kNearby, *t.position(cs("BAW468"))).upM == doctest::Approx(0).epsilon(0.001));
}

// --- Wingspans

TEST_CASE("a listed target has MSFS's wingspan") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, 79.8, "", kNoHeading);
    CHECK(t.airframe(cs("UAE1CL")).spanM == 79.8);
}

TEST_CASE("a wingspan of 0 is unknown") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, 0, "", kNoHeading);
    CHECK_FALSE(t.airframe(cs("UAE1CL")).spanM.has_value());
}

TEST_CASE("a wingspan just under the narrowest is unknown") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, msfs::kMinSpanM - 0.1, "", kNoHeading);
    CHECK_FALSE(t.airframe(cs("UAE1CL")).spanM.has_value());
}

TEST_CASE("the narrowest wingspan is real") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, msfs::kMinSpanM, "", kNoHeading);
    CHECK(t.airframe(cs("UAE1CL")).spanM == msfs::kMinSpanM);
}

TEST_CASE("the widest wingspan is real") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, msfs::kMaxSpanM, "", kNoHeading);
    CHECK(t.airframe(cs("UAE1CL")).spanM == msfs::kMaxSpanM);
}

TEST_CASE("a wingspan just over the widest is unknown") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, msfs::kMaxSpanM + 0.1, "", kNoHeading);
    CHECK_FALSE(t.airframe(cs("UAE1CL")).spanM.has_value());
}

TEST_CASE("a wingspan that isn't a number is unknown") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, std::numeric_limits<double>::quiet_NaN(), "", kNoHeading);
    CHECK_FALSE(t.airframe(cs("UAE1CL")).spanM.has_value());
}

TEST_CASE("another aircraft's wingspan is not given") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, 79.8, "", kNoHeading);
    CHECK(t.airframe(cs("BAW752")) == rig::Airframe{});
}

TEST_CASE("a wingspan is not given before the target is found") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    CHECK_FALSE(t.airframe(cs("UAE1CL")).spanM.has_value());
}

TEST_CASE("a listing of the target says so") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    CHECK(t.listed(7, "UAE1CL", kNearby, 79.8, "", kNoHeading));
}

TEST_CASE("a listing of another aircraft says it isn't the target") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    CHECK_FALSE(t.listed(8, "BAW752", kNearby, 79.8, "", kNoHeading));
}

TEST_CASE("a listed target has its type from ATC MODEL") {
    msfs::Traffic t;
    t.want(cs("UAE1CL"));
    t.listed(7, "UAE1CL", kNearby, 79.8, "A388", kNoHeading);
    CHECK(t.airframe(cs("UAE1CL")).type == "A388");
}

TEST_CASE("a target without a real wingspan has its type's") {
    msfs::Traffic t;
    t.want(cs("BAW468"));
    t.listed(7, "BAW468", kNearby, 0, "B77W", kNoHeading);
    CHECK(t.airframe(cs("BAW468")).spanM == 64.8);
}

TEST_CASE("MSFS's own wingspan wins over its type's") {
    msfs::Traffic t;
    t.want(cs("BAW468"));
    t.listed(7, "BAW468", kNearby, 60, "B77W", kNoHeading);
    CHECK(t.airframe(cs("BAW468")).spanM == 60);
}

TEST_CASE("a target of a type not in the table has no wingspan") {
    msfs::Traffic t;
    t.want(cs("BAW468"));
    t.listed(7, "BAW468", kNearby, 0, "ZZZZ", kNoHeading);
    CHECK_FALSE(t.airframe(cs("BAW468")).spanM.has_value());
}

TEST_CASE("an ATC MODEL that is the type is taken whole") { CHECK(msfs::icaoTypeOf("B77W") == "B77W"); }

TEST_CASE("an ATC MODEL's type is upper-cased and trimmed") { CHECK(msfs::icaoTypeOf(" b77w ") == "B77W"); }

TEST_CASE("an ATC MODEL localisation key gives its type") {
    CHECK(msfs::icaoTypeOf("TT:ATCCOM.AC_MODEL_A320.0.text") == "A320");
}

TEST_CASE("an ATC MODEL localisation key with a space gives its type") {
    CHECK(msfs::icaoTypeOf("TT:ATCCOM.AC_MODEL B738.0.text") == "B738");
}

TEST_CASE("an empty ATC MODEL has no type") { CHECK_FALSE(msfs::icaoTypeOf("").has_value()); }

TEST_CASE("a one-letter ATC MODEL has no type") { CHECK_FALSE(msfs::icaoTypeOf("A").has_value()); }

TEST_CASE("a two-letter ATC MODEL is a type") { CHECK(msfs::icaoTypeOf("C5") == "C5"); }

TEST_CASE("an ATC MODEL longer than a type designator has no type") {
    CHECK_FALSE(msfs::icaoTypeOf("A320N").has_value());
}

TEST_CASE("the target report carries its type") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "UAE1CL", 2));
    h.traffic.listed(7, "UAE1CL", kNearby, 79.8, "A388", kNoHeading);
    h.core.frame(kT0);
    CHECK(h.core.report().target->aircraftType == "A388");
}

TEST_CASE("the target report carries its wingspan") {
    Held h;
    h.core.received(intent(true, 1, kTowerView, "UAE1CL", 2));
    h.traffic.listed(7, "UAE1CL", kNearby, 79.8, "", kNoHeading);
    h.core.frame(kT0);
    CHECK(h.core.report().target->spanM == 79.8);
}

// --- Look and zoom keys (issue #31, ADR 0012)

TEST_CASE("a held camera moves the target on screen by the intent's nudge") {
    Held h;
    protocol::Intent nudged = intent(true, 1, kTowerView, "BAW752", 2);
    nudged.nudge = {0.25, 0};
    h.core.received(nudged);
    h.traffic.listed(7, "BAW752", rig::fromEnu({51.154355, -0.183988, 106.1}, {0, 800, 0}), 0, "",
                     kNoHeading);
    CHECK(h.core.frame(kT0)->aim.headingDeg ==
          doctest::Approx(360 - std::atan(0.25 * rig::kViewWidthPerRange / 2) * 180 / std::numbers::pi));
}

TEST_CASE("a key while the camera is held is counted") {
    Held h;
    h.core.keyDown(sim::Key::LookUp, kT0);
    CHECK(h.core.report().keys.lookUp == 1);
}

TEST_CASE("a key while the camera is interrupted is counted") {
    Held h;
    h.core.rejected(kT0);
    h.core.keyDown(sim::Key::LookUp, kT0);
    CHECK(h.core.report().keys.lookUp == 1);
}

TEST_CASE("a key without the camera is not counted") {
    msfs::Traffic traffic;
    msfs::Core core{traffic};
    core.keyDown(sim::Key::LookUp, kT0);
    CHECK(core.report().keys.lookUp == 0);
}

TEST_CASE("a key let go and pressed again is counted again") {
    Held h;
    h.core.keyDown(sim::Key::ZoomOut, kT0);
    h.core.keyUp(sim::Key::ZoomOut);
    h.core.keyDown(sim::Key::ZoomOut, kT0 + 1ms);
    CHECK(h.core.report().keys.zoomOut == 2);
}

// --- The aircraft near the camera, for `label all` (ADR 0015)

namespace {

// A core holding the camera, looking for the aircraft near it, as `label all` has it.
struct Labelling : Held {
    msfs::Clock::time_point now = kT0;
    Labelling() {
        core.neighbours().want(true);
        core.neighbours().user(at(-500, 0));
        step();
    }
    void step(msfs::Clock::duration by = 0ms) {
        now += by;
        core.tick(now);
        core.frame(now);
    }
    // An aircraft `ahead` metres along the view and `right` of it.
    void place(std::uint32_t id, const char* atcId, double ahead, double right = 0) {
        core.neighbours().listed(id, atcId, at(ahead, right), msfs::airframeFor(36, "A320"), 90);
    }
    static rig::GeoPoint at(double ahead, double right) {
        const rig::GeoPoint camera{kTowerView.latDeg, kTowerView.lonDeg, kTowerView.altM};
        return rig::shifted(rig::shifted(camera, kTowerView.headingDeg, ahead, 0), kTowerView.headingDeg + 90,
                            right, 0);
    }
    std::vector<std::string> seen() const {
        std::vector<std::string> names;
        for (const auto& n : core.report().neighbours) names.push_back(n.callsign);
        return names;
    }
};

using Names = std::vector<std::string>;

}  // namespace

TEST_CASE("the aircraft near and in front of the camera are reported, nearest first") {
    Labelling l;
    l.place(1, "BAW613", 5000);
    l.place(2, "g-abcd", 1000);
    l.place(3, "FAR1", 6000);
    l.place(4, "BEHIND1", -1000);
    l.place(5, "", 900);
    l.step(16ms);
    CHECK(l.seen() == Names{"GABCD", "BAW613"});
    const auto n = l.core.report().neighbours.at(0);
    CHECK(n.airframe.type == "A320");
    CHECK(n.rangeM == doctest::Approx(1000).epsilon(0.01));
}
TEST_CASE("the aircraft followed isn't one of the others") {
    Labelling l;
    l.place(1, "BAW613", 5000);
    l.place(2, "EZY41PR", 1000);
    l.step(16ms);
    l.core.received(intent(true, 1, kTowerView, "EZY41PR", 2));
    CHECK(l.seen() == Names{"BAW613"});
}
TEST_CASE("of two aircraft with one callsign, the nearer is reported") {
    Labelling l;
    l.place(1, "BAW613", 5000);
    l.place(2, "BAW613", 1000);
    l.step(16ms);
    REQUIRE(l.core.report().neighbours.size() == 1);
    CHECK(l.core.report().neighbours[0].rangeM < 2000);
}
TEST_CASE("no aircraft are reported or looked for unless wanted") {
    Labelling l;
    l.place(1, "BAW613", 1000);
    l.step(16ms);
    l.core.neighbours().want(false);
    CHECK(l.seen().empty());
    CHECK_FALSE(l.core.neighbours().scanDue());
    CHECK(l.core.neighbours().followed().empty());
}
TEST_CASE("no other aircraft are reported while the camera swings to a new target") {
    Labelling l;
    l.place(1, "BAW613", 3000, 1500);
    l.traffic.want(cs("EZY41PR"));
    l.core.received(intent(true, 1, kTowerView, "EZY41PR", 2));
    bool hidden = false;
    for (int i = 0; i < 900; ++i) {
        l.traffic.listed(9, "EZY41PR", Labelling::at(4000, 3000), 36, "A320", 90);
        l.core.neighbours().moved(1, Labelling::at(3000, 1500), 90);
        l.step(16ms);
        hidden = hidden || l.seen().empty();
    }
    CHECK(hidden);
    CHECK(l.seen() == Names{"BAW613"});
}
TEST_CASE("other aircraft are hidden briefly when the camera cuts to a new target, then in place") {
    Labelling l;
    auto cut = intent(true, 1, kTowerView, "EZY41PR", 2);
    cut.cutToTarget = true;
    l.place(1, "BAW613", 3000, 1500);
    l.traffic.want(cs("EZY41PR"));
    l.traffic.listed(9, "EZY41PR", Labelling::at(4000, 3000), 36, "A320", 90);
    l.core.received(cut);
    l.step(16ms);
    CHECK(l.seen().empty());
    for (int i = 0; i < 25; ++i) {
        l.core.neighbours().moved(1, Labelling::at(3000, 1500), 90);
        l.step(16ms);
    }
    REQUIRE(l.seen() == Names{"BAW613"});
    // It hasn't moved, so the cut isn't taken for movement.
    const auto first = l.core.report().neighbours.at(0).seenAt;
    l.core.neighbours().moved(1, Labelling::at(3000, 1500), 90);
    l.step(16ms);
    CHECK(l.core.report().neighbours.at(0).seenAt.rightShare == doctest::Approx(first.rightShare));
}
TEST_CASE("the aircraft are listed now and then, and those near followed every frame") {
    Labelling l;
    CHECK(l.core.neighbours().scanDue());
    CHECK_FALSE(l.core.neighbours().scanDue());
    l.place(1, "BAW613", 1000);
    l.place(2, "FAR1", 20000);
    l.step(16ms);
    CHECK(l.core.neighbours().followed() == std::vector<std::uint32_t>{1});
    l.step(2s);
    CHECK(l.core.neighbours().scanDue());
}
TEST_CASE("an aircraft with no update for a while is gone") {
    Labelling l;
    l.place(1, "BAW613", 1000);
    l.step(msfs::kNeighbourTuning.stale + 1ms);
    CHECK(l.seen().empty());
    CHECK(l.core.neighbours().followed().empty());
}
TEST_CASE("the followed aircraft's phase is reported from beyond 10 NM, as the listing reaches it") {
    Labelling l;
    l.core.received(intent(true, 1, kTowerView, "BAW613"));
    l.core.neighbours().want(false, sim::kNearFlyingM);
    const auto far = Labelling::at(13 * 1852, 0);
    l.traffic.at(l.now);
    l.traffic.listed(1, "BAW613", far, 36, "A320", 90);
    l.step();
    l.core.neighbours().user(Labelling::at(0, 0));
    CHECK(l.core.neighbours().scanRadiusM() > 13 * 1852);
    l.core.neighbours().listed(1, "BAW613", far, msfs::airframeFor(36, "A320"), 90, 2500);
    l.step();
    CHECK(l.core.report().nearby.value().empty());
    CHECK(l.core.report().target.value().phase == protocol::AircraftPhase::FLYING);
}
TEST_CASE("the listing reaches the camera from the user's aircraft") {
    Labelling l;
    const auto radius = [&](double ahead) {
        l.core.neighbours().user(Labelling::at(ahead, 0));
        return l.core.neighbours().scanRadiusM();
    };
    CHECK(radius(0) >= sim::kNearM);
    CHECK(radius(50000) >= 50000 + sim::kNearM);
    CHECK(radius(900000) == sim::kMostScanRadiusM);
}
TEST_CASE("an aircraft crossing the view is reported a little ahead of where it is") {
    Labelling l;
    l.place(1, "BAW613", 1000);
    // 70 m/s across, 1 km away.
    double across = 0;
    for (int i = 0; i < 120; ++i) {
        across += 70 * 0.016;
        l.core.neighbours().moved(1, Labelling::at(1000, across), kNoHeading);
        l.step(16ms);
    }
    const double share = across / 1000 / rig::kViewWidthPerRange;
    const double lead = 70 * msfs::kNeighbourTuning.leadSeconds / 1000 / rig::kViewWidthPerRange;
    CHECK(l.core.report().neighbours.at(0).seenAt.rightShare / l.core.report().neighbours.at(0).zoom ==
          doctest::Approx(share + lead).epsilon(0.02));
}
TEST_CASE("an aircraft at the edge of the picture is reported there, however wide the view") {
    // Level, so that right in the view is right on the ground.
    protocol::View view = kTowerView;
    view.pitchDeg = 0;
    std::int64_t seq = 2;
    for (const double zoom : {0.55, 1.0, 8.0}) {
        CAPTURE(zoom);
        view.zoom = zoom;
        Labelling l;
        l.core.received(intent(true, 1, view, std::nullopt, seq++));
        // A picture 1.6 times as wide as it is high, and `fovFor` high.
        const double edge = 1.6 * std::tan(msfs::fovFor(zoom) / 2);
        l.place(1, "BAW613", 1000, 1000 * edge);
        // The zoom eases there.
        for (int i = 0; i < 200; ++i) {
            l.core.neighbours().moved(1, Labelling::at(1000, 1000 * edge), kNoHeading);
            l.step(16ms);
        }
        CHECK(l.core.report().neighbours.at(0).seenAt.rightShare == doctest::Approx(0.5).epsilon(0.005));
    }
}
TEST_CASE("the followed aircraft is reported where a wide view shows it when the look keys move it") {
    Labelling l;
    protocol::View view = kTowerView;
    view.zoom = 0.55;
    auto wide = intent(true, 1, view, "EZY41PR", 2);
    wide.nudge.rightShare = 0.3;
    wide.cutToTarget = true;
    l.traffic.want(cs("EZY41PR"));
    l.core.received(wide);
    for (int i = 0; i < 40; ++i) {
        l.traffic.listed(9, "EZY41PR", Labelling::at(1000, 0), 36, "A320", 90);
        l.step(16ms);
    }
    const double right = 0.3 * rig::kViewWidthPerRange / 0.55;
    CHECK(l.core.report().target.value().rightShare.value() ==
          doctest::Approx(right / (1.6 * 2 * std::tan(msfs::fovFor(0.55) / 2))).epsilon(0.01));
}
namespace {
// How far apart a label put in the picture at each frame, and the aircraft when the label is drawn, are at
// the most, in shares of the view's width. `label` and `seen` have a place for every 8 ms.
double farthestOff(const std::vector<double>& label, const std::vector<double>& seen) {
    const auto lead = static_cast<std::size_t>(std::lround(msfs::kNeighbourTuning.leadSeconds / 0.008));
    double most = 0;
    for (std::size_t i = 0; i + lead < seen.size(); ++i)
        most = std::max(most, std::abs(label.at(i) - seen.at(i + lead)));
    return most;
}
// How far right `at` is in the picture MSFS shows with the camera in `pose`.
double rightInPicture(const msfs::Pose& pose, rig::GeoPoint at) {
    return rig::placeInView(rig::toEnu(pose.camera, at), pose.aim, msfs::viewWidthPerRangeAt(pose.zoom),
                            pose.zoom)
        .value()
        .rightShare;
}
}  // namespace
TEST_CASE("a label stays on a parked aircraft while the view pans and zooms, and when it stops") {
    Labelling l;
    protocol::View view = kTowerView;
    view.zoom = 0.7;
    l.core.received(intent(true, 1, view, std::nullopt, 2));
    l.place(1, "BAW613", 300, 60);
    for (int i = 0; i < 200; ++i) l.step(8ms);
    std::int64_t seq = 3;
    const auto movedTo = [&](double right, double zoom) {
        view.headingDeg += right;
        view.zoom = zoom;
        l.core.received(intent(true, 1, view, std::nullopt, seq++));
        std::vector<double> label, seen;
        for (int i = 0; i < 250; ++i) {
            l.core.neighbours().moved(1, Labelling::at(300, 60), kNoHeading);
            l.now += 8ms;
            l.core.tick(l.now);
            seen.push_back(rightInPicture(l.core.frame(l.now).value(), Labelling::at(300, 60)));
            label.push_back(l.core.report().neighbours.at(0).seenAt.rightShare);
        }
        CHECK(std::abs(seen.back() - seen.front()) > 0.02);
        return farthestOff(label, seen);
    };
    CHECK(movedTo(8, 0.7) < 0.001);
    CHECK(movedTo(-12, 0.7) < 0.001);
    CHECK(movedTo(0, 1.0) < 0.001);
    CHECK(movedTo(5, 0.7) < 0.001);
}
TEST_CASE("labels stay on the aircraft while the camera follows one and a look key moves the view") {
    Labelling l;
    l.traffic.want(cs("EZY41PR"));
    auto follow = intent(true, 1, kTowerView, "EZY41PR", 2);
    follow.cutToTarget = true;
    l.core.received(follow);
    l.place(1, "BAW613", 1000, 100);
    double across = 0;
    std::vector<double> label, seen, followedLabel, followedSeen;
    for (int i = 0; i < 500; ++i) {
        if (i == 250) {
            follow.seq = 3;
            follow.nudge.rightShare = 0.1;
            l.core.received(follow);
        }
        // 70 m/s across, 1 km away.
        across += 70 * 0.008;
        const rig::GeoPoint target = Labelling::at(1000, across), parked = Labelling::at(1000, 100);
        l.now += 8ms;
        l.traffic.listed(9, "EZY41PR", target, 36, "A320", std::nan(""));
        l.core.neighbours().moved(1, parked, kNoHeading);
        l.core.tick(l.now);
        const msfs::Pose pose = l.core.frame(l.now).value();
        if (i < 250) continue;
        seen.push_back(rightInPicture(pose, parked));
        label.push_back(l.core.report().neighbours.at(0).seenAt.rightShare);
        followedSeen.push_back(rightInPicture(pose, target));
        followedLabel.push_back(l.core.report().target.value().rightShare.value());
    }
    CHECK(std::abs(seen.back() - seen.front()) > 0.05);
    CHECK(farthestOff(label, seen) < 0.002);
    CHECK(farthestOff(followedLabel, followedSeen) < 0.002);
}
TEST_CASE("the user's own aircraft isn't reported") {
    Labelling l;
    l.place(1, "GOWN", 1000);
    l.place(2, "BAW613", 1100);
    l.core.neighbours().user(Labelling::at(1005, 0));
    l.step(16ms);
    CHECK(l.seen() == Names{"BAW613"});
}
TEST_CASE("the aircraft in the picture are followed every frame before nearer ones behind the camera") {
    Labelling l;
    for (std::uint32_t i = 0; i < sim::kMostNear; ++i)
        l.place(100 + i, ("BEHIND" + std::to_string(i)).c_str(), -500);
    l.place(1, "BAW613", 5000);
    l.step(16ms);
    const auto followed = l.core.neighbours().followed();
    CHECK(followed.size() == sim::kMostNear);
    CHECK(followed.at(0) == 1);
}
TEST_CASE("an aircraft flying is reported from further out, and before those on the ground") {
    Labelling l;
    double ahead = 9 * 1852;
    l.place(1, "BAW613", ahead);
    l.place(2, "PARKED1", 1000);
    l.place(3, "PARKED2", 5 * 1852);
    const auto fly = [&](double mps, int seconds) {
        for (int i = 0; i < seconds * 50; ++i) {
            ahead -= mps * 0.02;
            l.core.neighbours().moved(1, Labelling::at(ahead, 0), kNoHeading);
            if (i % 100 == 0) {
                l.place(2, "PARKED1", 1000);
                l.place(3, "PARKED2", 5 * 1852);
            }
            l.step(20ms);
        }
    };
    l.step(20ms);
    CHECK(l.seen() == Names{"PARKED1"});
    fly(70, 3);
    CHECK(l.seen() == Names{"BAW613", "PARKED1"});
    CHECK(l.core.neighbours().followed().at(0) == 1);
    // Slow for an approach, but not landed.
    fly(35, 3);
    CHECK(l.seen() == Names{"BAW613", "PARKED1"});
    fly(10, 3);
    CHECK(l.seen() == Names{"PARKED1"});
}
TEST_CASE("an aircraft flying is known from the listings alone") {
    Labelling l;
    for (int i = 0; i < 3; ++i) {
        l.place(1, "BAW613", 9 * 1852 - 140 * i);
        l.step(2s);
    }
    CHECK(l.seen() == Names{"BAW613"});
}
TEST_CASE("an aircraft is active once it moves, and for a while after it stops") {
    Labelling l;
    double ahead = 1000;
    const auto active = [&] { return l.core.report().neighbours.at(0).active; };
    const auto keep = [&](std::chrono::seconds time) {
        for (auto t = 0s; t < time; t += 1s) {
            l.core.neighbours().moved(1, Labelling::at(ahead, 0), 90);
            l.step(1s);
        }
    };
    l.place(1, "BAW613", ahead);
    keep(10s);
    CHECK_FALSE(active());
    ahead += sim::kActiveM - 5;  // not far enough
    keep(1s);
    CHECK_FALSE(active());
    ahead += 10;  // a push back, slowly
    keep(1s);
    CHECK(active());
    keep(std::chrono::minutes(4));
    CHECK(active());
    keep(std::chrono::minutes(2));
    CHECK_FALSE(active());
}
TEST_CASE("the sim's time is reported, and one that isn't a time isn't") {
    using namespace std::chrono;
    CHECK(msfs::simTime(3661, 27, 12, 2026) == sys_days{2026y / 12 / 27} + 1h + 1min + 1s);
    CHECK_FALSE(msfs::simTime(0, 30, 2, 2026));
    CHECK_FALSE(msfs::simTime(0, 0, 0, 0));
    CHECK_FALSE(msfs::simTime(std::numeric_limits<double>::quiet_NaN(), 1, 1, 2026));
    Held h;
    CHECK_FALSE(h.core.report().time);
    h.core.time(msfs::simTime(0, 1, 1, 2026));
    CHECK(h.core.report().time == sys_days{2026y / 1 / 1});
}
