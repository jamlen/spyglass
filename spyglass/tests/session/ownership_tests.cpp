// Rules from ADR 0001 rules 6–8, ADR 0010 and issue #15.
#include <doctest/doctest.h>

#include <stdexcept>

#include "spyglass/session/ownership.h"

using namespace spyglass::session::ownership;
using namespace std::chrono_literals;

namespace {

// Not the clock's epoch, so a rule measured from it rather than from a rejection fails.
const Clock::time_point kT0 = Clock::time_point{} + 1h;

Transition stay(State s) { return {std::move(s), std::nullopt}; }

Transition to(State s, std::optional<CameraAction> action = std::nullopt) { return {std::move(s), action}; }

StatusReceived status(CameraAvailability a) { return StatusReceived{a}; }

const Interrupted kInterrupted{kT0, 1};

}  // namespace

// --- Acquiring and releasing

TEST_CASE("an acquire request when idle starts acquiring") {
    CHECK(next(Idle{}, AcquireRequested{}) == to(Acquiring{}, CameraAction::Acquire));
}

TEST_CASE("an acquired status while acquiring starts tracking") {
    CHECK(next(Acquiring{}, status(CameraAvailability::Acquired)) == to(Tracking{}));
}

TEST_CASE("a not-acquired status while acquiring keeps waiting") {
    // The reply to subscribing can arrive before the reply to acquiring.
    CHECK(next(Acquiring{}, status(CameraAvailability::NotAcquired)) == stay(Acquiring{}));
}

TEST_CASE("a user-disabled status while acquiring is a loss") {
    CHECK(next(Acquiring{}, status(CameraAvailability::UserDisabled)) == to(Lost{LossReason::UserDisabled}));
}

TEST_CASE("a rejection while acquiring is a refusal") {
    CHECK(next(Acquiring{}, CameraRejected{kT0}) == to(Lost{LossReason::Refused}));
}

TEST_CASE("an acquired status while tracking keeps tracking") {
    CHECK(next(Tracking{}, status(CameraAvailability::Acquired)) == stay(Tracking{}));
}

TEST_CASE("a not-acquired status while tracking is a loss, without a release") {
    // Releasing a camera Spyglass no longer holds only raises another CAMERA_API exception.
    CHECK(next(Tracking{}, status(CameraAvailability::NotAcquired)) == to(Lost{LossReason::NotAcquired}));
}

TEST_CASE("an acquired-by-other status while tracking is a loss") {
    CHECK(next(Tracking{}, status(CameraAvailability::AcquiredByOther)) ==
          to(Lost{LossReason::AcquiredByOther}));
}

TEST_CASE("a user-disabled status while tracking is a loss") {
    CHECK(next(Tracking{}, status(CameraAvailability::UserDisabled)) == to(Lost{LossReason::UserDisabled}));
}

TEST_CASE("a lost camera is not taken back by a status change") {
    CHECK(next(Lost{LossReason::UserDisabled}, status(CameraAvailability::NotAcquired)) ==
          stay(Lost{LossReason::UserDisabled}));
}

TEST_CASE("an acquire request after a loss acquires again") {
    CHECK(next(Lost{LossReason::UserDisabled}, AcquireRequested{}) == to(Acquiring{}, CameraAction::Acquire));
}

TEST_CASE("an acquire request while tracking changes nothing") {
    CHECK(next(Tracking{}, AcquireRequested{}) == stay(Tracking{}));
}

TEST_CASE("a release request while tracking releases") {
    CHECK(next(Tracking{}, ReleaseRequested{}) == to(Idle{}, CameraAction::Release));
}

TEST_CASE("a release request while acquiring releases") {
    CHECK(next(Acquiring{}, ReleaseRequested{}) == to(Idle{}, CameraAction::Release));
}

TEST_CASE("a release request after a loss goes idle without a release") {
    CHECK(next(Lost{LossReason::NotAcquired}, ReleaseRequested{}) == to(Idle{}));
}

TEST_CASE("the plugin going away while tracking releases") {
    CHECK(next(Tracking{}, PluginGone{}) == to(Idle{}, CameraAction::Release));
}

TEST_CASE("the plugin going away while acquiring releases") {
    CHECK(next(Acquiring{}, PluginGone{}) == to(Idle{}, CameraAction::Release));
}

TEST_CASE("the plugin going away after a loss goes idle without a release") {
    CHECK(next(Lost{LossReason::UserDisabled}, PluginGone{}) == to(Idle{}));
}

TEST_CASE("the sim disconnecting while tracking is a loss") {
    CHECK(next(Tracking{}, SimDisconnected{}) == to(Lost{LossReason::SimDisconnected}));
}

TEST_CASE("the sim disconnecting while idle stays idle") {
    CHECK(next(Idle{}, SimDisconnected{}) == stay(Idle{}));
}

TEST_CASE("the sim disconnecting while acquiring is a loss") {
    // No status reply will ever come, so waiting would hang.
    CHECK(next(Acquiring{}, SimDisconnected{}) == to(Lost{LossReason::SimDisconnected}));
}

TEST_CASE("the sim disconnecting after a loss replaces the reason") {
    CHECK(next(Lost{LossReason::UserDisabled}, SimDisconnected{}) == to(Lost{LossReason::SimDisconnected}));
}

TEST_CASE("an acquired-by-other status while acquiring is a loss") {
    CHECK(next(Acquiring{}, status(CameraAvailability::AcquiredByOther)) ==
          to(Lost{LossReason::AcquiredByOther}));
}

TEST_CASE("an acquire request while acquiring does not ask again") {
    CHECK(next(Acquiring{}, AcquireRequested{}) == stay(Acquiring{}));
}

TEST_CASE("a status while idle is ignored") {
    // Subscribing to the camera status draws a not-acquired reply before anything is asked.
    CHECK(next(Idle{}, status(CameraAvailability::NotAcquired)) == stay(Idle{}));
}

TEST_CASE("a release request while idle sends no release") {
    CHECK(next(Idle{}, ReleaseRequested{}) == stay(Idle{}));
}

TEST_CASE("the plugin going away while idle sends no release") {
    CHECK(next(Idle{}, PluginGone{}) == stay(Idle{}));
}

TEST_CASE("an acquired status after a loss does not take the camera back") {
    CHECK(next(Lost{LossReason::UserDisabled}, status(CameraAvailability::Acquired)) ==
          stay(Lost{LossReason::UserDisabled}));
}

TEST_CASE("a rejection after a loss keeps the reason") {
    CHECK(next(Lost{LossReason::UserDisabled}, CameraRejected{kT0}) == stay(Lost{LossReason::UserDisabled}));
}

TEST_CASE("an unknown camera status is an error") {
    // A raw value cast by an adapter; it must not be read as "acquired".
    CHECK_THROWS_WITH_AS(next(Acquiring{}, status(static_cast<CameraAvailability>(99))),
                         doctest::Contains("[CORE-OWN-1]"), std::invalid_argument);
}

TEST_CASE("a rejection while idle is ignored") {
    // Late exceptions from updates sent before a release arrive after it.
    CHECK(next(Idle{}, CameraRejected{kT0}) == stay(Idle{}));
}

// --- X-Plane taking the camera back

TEST_CASE("a view change while tracking is a loss, without a release") {
    CHECK(next(Tracking{}, ViewChanged{}) == to(Lost{LossReason::ViewChanged}));
}

TEST_CASE("a view change while acquiring is a loss") {
    CHECK(next(Acquiring{}, ViewChanged{}) == to(Lost{LossReason::ViewChanged}));
}

TEST_CASE("a view change while interrupted is a loss") {
    CHECK(next(kInterrupted, ViewChanged{}) == to(Lost{LossReason::ViewChanged}));
}

TEST_CASE("a view change after a loss keeps the reason") {
    CHECK(next(Lost{LossReason::UserDisabled}, ViewChanged{}) == stay(Lost{LossReason::UserDisabled}));
}

TEST_CASE("a view change while idle is ignored") { CHECK(next(Idle{}, ViewChanged{}) == stay(Idle{})); }

// --- Interrupted (issue #15)

TEST_CASE("a rejection while tracking is an interruption, not a loss") {
    CHECK(next(Tracking{}, CameraRejected{kT0}) == to(Interrupted{kT0, 1}));
}

TEST_CASE("another rejection while interrupted restarts the quiet spell and counts it") {
    CHECK(next(kInterrupted, CameraRejected{kT0 + 800ms}) == to(Interrupted{kT0 + 800ms, 2}));
}

TEST_CASE("a quiet spell ends the interruption") {
    CHECK(next(kInterrupted, Tick{kT0 + kQuietSpell}) == to(Tracking{}));
}

TEST_CASE("a shorter gap leaves the camera interrupted") {
    CHECK(next(kInterrupted, Tick{kT0 + kQuietSpell - 1ms}) == stay(kInterrupted));
}

TEST_CASE("the quiet spell is counted from the last rejection") {
    const State later = next(kInterrupted, CameraRejected{kT0 + 800ms}).state;
    CHECK(next(later, Tick{kT0 + kQuietSpell + 500ms}) == stay(later));
}

TEST_CASE("the quiet spell is counted from the last rejection, not the first") {
    const State later = next(kInterrupted, CameraRejected{kT0 + 800ms}).state;
    CHECK(next(later, Tick{kT0 + 800ms + kQuietSpell}) == to(Tracking{}));
}

TEST_CASE("a probe rejected every second keeps the camera interrupted") {
    // A rejection only answers a pose, so while a menu is open they come one probe apart.
    State s = kInterrupted;
    for (int probe = 1; probe <= 5; ++probe) {
        const auto sent = kT0 + probe * kProbeInterval;
        s = next(s, Tick{sent + 100ms}).state;
        s = next(s, CameraRejected{sent + 100ms}).state;
    }
    CHECK(s == State{Interrupted{kT0 + 5 * kProbeInterval + 100ms, 6}});
}

TEST_CASE("an out-of-order rejection does not shorten the quiet spell") {
    const State s = next(Interrupted{kT0 + 800ms, 2}, CameraRejected{kT0 + 300ms}).state;
    CHECK(next(s, Tick{kT0 + 300ms + kQuietSpell}) == stay(s));
}

TEST_CASE("an out-of-order rejection is still counted") {
    CHECK(next(Interrupted{kT0 + 800ms, 2}, CameraRejected{kT0 + 300ms}) == to(Interrupted{kT0 + 800ms, 3}));
}

TEST_CASE("a tick from before the last rejection leaves the camera interrupted") {
    CHECK(next(kInterrupted, Tick{kT0 - 10s}) == stay(kInterrupted));
}

TEST_CASE("an acquired status while interrupted stays interrupted") {
    // The sim keeps reporting the camera as acquired while a menu is open (MSFS spike finding 18).
    CHECK(next(kInterrupted, status(CameraAvailability::Acquired)) == stay(kInterrupted));
}

TEST_CASE("a not-acquired status while interrupted is a loss") {
    CHECK(next(kInterrupted, status(CameraAvailability::NotAcquired)) == to(Lost{LossReason::NotAcquired}));
}

TEST_CASE("a user-disabled status while interrupted is a loss") {
    CHECK(next(kInterrupted, status(CameraAvailability::UserDisabled)) == to(Lost{LossReason::UserDisabled}));
}

TEST_CASE("a release request while interrupted releases") {
    CHECK(next(kInterrupted, ReleaseRequested{}) == to(Idle{}, CameraAction::Release));
}

TEST_CASE("the plugin going away while interrupted releases") {
    CHECK(next(kInterrupted, PluginGone{}) == to(Idle{}, CameraAction::Release));
}

TEST_CASE("the sim disconnecting while interrupted is a loss") {
    CHECK(next(kInterrupted, SimDisconnected{}) == to(Lost{LossReason::SimDisconnected}));
}

TEST_CASE("an acquire request while interrupted changes nothing") {
    CHECK(next(kInterrupted, AcquireRequested{}) == stay(kInterrupted));
}

TEST_CASE("an acquired-by-other status while interrupted is a loss") {
    CHECK(next(kInterrupted, status(CameraAvailability::AcquiredByOther)) ==
          to(Lost{LossReason::AcquiredByOther}));
}

TEST_CASE("time passing while tracking changes nothing") {
    CHECK(next(Tracking{}, Tick{kT0 + 10s}) == stay(Tracking{}));
}

// --- Pose rate

TEST_CASE("no poses are sent while idle") { CHECK(poseRate(Idle{}) == PoseRate::None); }

TEST_CASE("no poses are sent while acquiring") { CHECK(poseRate(Acquiring{}) == PoseRate::None); }

TEST_CASE("a pose is sent every frame while tracking") {
    CHECK(poseRate(Tracking{}) == PoseRate::EveryFrame);
}

TEST_CASE("poses only probe while interrupted") { CHECK(poseRate(kInterrupted) == PoseRate::Probe); }

TEST_CASE("no poses are sent after a loss") {
    CHECK(poseRate(Lost{LossReason::NotAcquired}) == PoseRate::None);
}
