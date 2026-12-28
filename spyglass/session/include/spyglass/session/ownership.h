#pragma once

#include <chrono>
#include <optional>
#include <variant>

/// Who holds the sim's camera. Never driven by call return codes, which report success even after a
/// revoke (ADR 0001 rule 6).
namespace spyglass::session::ownership {

/// The clock that times rejections and ticks.
using Clock = std::chrono::steady_clock;

/// How often an interrupted camera sends a pose (ADR 0010 rule 2).
inline constexpr Clock::duration kProbeInterval = std::chrono::seconds(1);

/// How long rejections must stop before an interrupted camera counts as accepted again. A rejection
/// only answers a pose, so while a menu is open they come one probe apart: this must outlast a probe
/// interval and the rejection's delay, or an open menu flips between tracking and interrupted.
inline constexpr Clock::duration kQuietSpell = std::chrono::milliseconds(2500);

/// The sim's view of the add-on camera, as MSFS's camera status reports it.
enum class CameraAvailability {
    /// No add-on holds the camera.
    NotAcquired,
    /// Spyglass holds the camera.
    Acquired,
    /// Another add-on took the camera.
    AcquiredByOther,
    /// The user revoked or blocked add-on cameras in the sim's camera panel.
    UserDisabled,
};

/// Why Spyglass no longer holds the camera.
enum class LossReason {
    /// The sim reported the camera as not acquired.
    NotAcquired,
    /// Another add-on took the camera.
    AcquiredByOther,
    /// The user revoked or blocked add-on cameras.
    UserDisabled,
    /// The user picked another view in X-Plane, which takes the camera back.
    ViewChanged,
    /// The sim rejected the camera before it was ever acquired.
    Refused,
    /// The connection to the sim closed.
    SimDisconnected,
};

/// Not holding the camera, and not asked to.
struct Idle {
    friend bool operator==(const Idle&, const Idle&) = default;
};

/// Asked the sim for the camera; waiting for it to report that Spyglass has it.
struct Acquiring {
    friend bool operator==(const Acquiring&, const Acquiring&) = default;
};

/// Holding the camera and sending a pose every frame.
struct Tracking {
    friend bool operator==(const Tracking&, const Tracking&) = default;
};

/// Holding the camera, but the sim is rejecting poses, as it does while a menu is open (ADR 0010).
struct Interrupted {
    /// The latest rejection; the quiet spell is counted from it.
    Clock::time_point lastRejection;
    /// Rejections since the interruption began, at least 1, for one log line when it ends.
    int rejections;

    friend bool operator==(const Interrupted&, const Interrupted&) = default;
};

/// The camera was taken away. Only the user can ask for it again (ADR 0001 rule 7).
struct Lost {
    /// Requires a reason, so a default-built `Lost` can't pass for a real one.
    explicit Lost(LossReason r) : reason(r) {}

    /// Why the camera was lost; shown to the user.
    LossReason reason;

    friend bool operator==(const Lost&, const Lost&) = default;
};

/// Where ownership stands.
using State = std::variant<Idle, Acquiring, Tracking, Interrupted, Lost>;

/// The user asked for the camera.
struct AcquireRequested {};
/// The user asked to hand the camera back.
struct ReleaseRequested {};
/// The sim reported the camera's status.
struct StatusReceived {
    /// Requires the status, so a default-built event can't pass for "not acquired".
    explicit StatusReceived(CameraAvailability a) : availability(a) {}

    /// What the sim reported. A value outside the enum makes `next` throw `[CORE-OWN-1]`.
    CameraAvailability availability;
};
/// The sim rejected a camera call: MSFS's `CAMERA_API` exception.
struct CameraRejected {
    /// When the rejection arrived. One older than the last seen doesn't shorten the quiet spell.
    Clock::time_point at;
};
/// X-Plane took the camera back because the user picked another view.
struct ViewChanged {};
/// The connection to the sim closed.
struct SimDisconnected {};
/// The EuroScope plugin stopped sending messages (ADR 0002 rule 7).
struct PluginGone {};
/// Time passed. The app sends one each frame so an interruption can end.
struct Tick {
    /// The current time.
    Clock::time_point now;
};

/// Anything that can change ownership.
using Event = std::variant<AcquireRequested, ReleaseRequested, StatusReceived, CameraRejected, ViewChanged,
                           SimDisconnected, PluginGone, Tick>;

/// A call Spyglass must make to the sim's camera.
enum class CameraAction {
    /// Ask the sim for the camera.
    Acquire,
    /// Hand the camera back to the sim.
    Release,
};

/// The state after an event, and the camera call it requires, if any.
struct Transition {
    /// The state after the event.
    State state;
    /// The camera call to make, if any.
    std::optional<CameraAction> action;

    friend bool operator==(const Transition&, const Transition&) = default;
};

/// The state after `event` in `state`. Throws `std::invalid_argument` (`[CORE-OWN-1]`) for a
/// `StatusReceived` whose availability is outside the enum.
Transition next(const State& state, const Event& event);

/// How often to send the sim a pose.
enum class PoseRate {
    /// Not at all.
    None,
    /// Every frame.
    EveryFrame,
    /// Every `kProbeInterval`: only to find out when the sim accepts poses again (issue #15).
    Probe,
};

/// How often to send a pose in `state`.
PoseRate poseRate(const State& state);

}  // namespace spyglass::session::ownership
