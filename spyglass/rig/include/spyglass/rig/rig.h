#pragma once

#include <chrono>
#include <optional>

#include "spyglass/rig/callsign.h"
#include "spyglass/rig/geo.h"
#include "spyglass/rig/traffic.h"

namespace spyglass::rig {

/// The clock frames are stepped by.
using Clock = std::chrono::steady_clock;

/// Auto-zoom's span for an aircraft whose wingspan isn't known (issue #33): an A320's, near enough.
inline constexpr double kDefaultSpanM = 40;
/// How wide MSFS's 16:10 view is at zoom 1, as a multiple of the distance: its field of view is
/// vertical, 0.8 rad, so the view is about 1.6 × 0.8 across.
inline constexpr double kViewWidthPerRange = 1.28;
/// Auto-zoom's share of the view's width for the wingspan, `autozoom on`: a bit under half, so the
/// aircraft's surroundings show around it.
inline constexpr double kAutoZoomShare = 0.45;
/// The share for `autozoom wide`: the aircraft small, with most of the picture for what is around it.
inline constexpr double kWideShare = 0.2;
/// The share for `autozoom spotter`: the tight shot, as a spotter's long lens frames it.
inline constexpr double kSpotterShare = 0.85;
/// How far ahead of the sim's position to aim, along the aircraft's heading, as a share of its span
/// (`kDefaultSpanM` when unknown). The position is about mid-wing, behind the middle of the fuselage
/// (PC tests of #34), and a shot erring towards the nose looks better than one towards the tail.
inline constexpr double kAimForwardSpan = 0.08;

/// The point to aim at on an aircraft at `position`: `kAimForwardSpan` of its span ahead along
/// `headingDeg`, when that is known and finite, and `upShare` of its span higher.
GeoPoint aimOn(GeoPoint position, std::optional<double> headingDeg, std::optional<double> spanM,
               double upShare);

/// Auto-zoom's limit, about a 1.4° field of view in MSFS: a long spotter's lens. An A320 starts
/// to look smaller beyond about 5 km with `autozoom wide`, 2.2 km with `on` and 1.2 km with `spotter`,
/// and past 5 km the three frame it the same.
inline constexpr double kMaxAutoZoom = 32;
/// The most the zoom changes in a second, as a factor, so it eases to a new target instead of jumping.
inline constexpr double kZoomRatePerSecond = 4;
/// How long the pan and the zoom take to reach full speed from rest, and to stop from it.
inline constexpr double kSpeedUpSeconds = 0.5;
/// A gap between frames longer than this is a new hold: the zoom is set at once, not eased.
inline constexpr Clock::duration kZoomEaseGap = std::chrono::milliseconds(500);

/// The fastest the camera turns, like an operator panning a fluid head (issue #40), unless the intent
/// sets another speed.
inline constexpr double kPanDegPerSecond = 30;
/// The slowest and fastest pan an intent may set (`cinematic <deg/s>`).
inline constexpr double kSlowestPanDegPerSecond = 10;
inline constexpr double kFastestPanDegPerSecond = 120;
/// How fast the turn speeds up and slows down.
inline constexpr double kPanAccelDegPerSecond2 = kPanDegPerSecond / kSpeedUpSeconds;
/// The widest a new target is found at, unless the view's own zoom is wider.
inline constexpr double kFindZoom = 1;
/// To find a new target, the camera pulls back only until the target is this share of the way from
/// the middle of the view to its edge: a target already in view is panned to without pulling back.
inline constexpr double kFindInViewShare = 0.75;
/// The fastest the camera turns while it pulls back to find a new target.
inline constexpr double kDriftDegPerSecond = 5;
/// How near the new target the swing must come before the camera pushes in on it.
inline constexpr double kPushInDeg = 3;

/// The camera has settled on a new target once the aim it wants is this near the middle of the view, in
/// shares of its width, and moves across it no faster than this a second, with the zoom changing no faster
/// than this in natural log a second. Not nearer: the aim trails a fast aircraft a little.
inline constexpr double kSettledShare = 0.15;
inline constexpr double kSettledSharePerSecond = 0.1;
inline constexpr double kSettledZoomRate = 0.2;
/// The zoom must also be this near its goal, in natural log.
inline constexpr double kSettledZoomOff = 0.1;

/// How long the camera isn't settled for while the sim looks for a new target, though it has stopped: a
/// little over the time MSFS takes. After that the sim probably doesn't have it.
inline constexpr Clock::duration kFindWait = std::chrono::seconds(4);

/// How long the camera isn't settled for after it cuts to a new target: the sims report ten times a second,
/// so the labels go in at least one report and come back in place, instead of sweeping across the picture.
inline constexpr Clock::duration kCutWait = std::chrono::milliseconds(250);

/// How far to move the target on screen from the centre, in shares of the view's width (ADR 0012).
struct Nudge {
    /// To the right; negative is left.
    double rightShare = 0;
    /// Up; negative is down.
    double upShare = 0;

    bool operator==(const Nudge&) const = default;
};

/// Where `target`, from the camera, is in a view along `aim` at `zoom`, measured from its centre: `Intent`
/// says what `viewWidthPerRange` is. Nothing when it is behind the camera.
std::optional<Nudge> placeInView(Enu target, Aim aim, double viewWidthPerRange, double zoom);

/// What the session wants from the camera. The session validates it: every number finite, and the
/// zoom above 0.
struct Intent {
    GeoPoint camera;
    /// The aircraft to aim at, or nothing for no target.
    std::optional<Callsign> target;
    /// Where the camera looks when it has no target, or has a target it has never found.
    Aim restingAim;
    /// Zoom factor: 1 is the sim's normal view, 2 magnifies twice.
    double zoom = 1.0;
    /// The share of the view's width (0 to 1) the target's wingspan should fill, zooming with its
    /// distance, between 1 and `kMaxAutoZoom`, instead of using `zoom`; nothing for off. With no target
    /// in sight, `zoom` is used.
    std::optional<double> autoZoom = std::nullopt;
    /// How wide the sim's view is at zoom 1, as a multiple of the distance, for auto-zoom.
    double viewWidthPerRange = kViewWidthPerRange;
    /// Where to put the target on screen.
    Nudge nudge{};
    /// Cut to a new target, or back to the resting aim, instead of gliding there (`cinematic off`).
    bool cutToTarget = false;
    /// The fastest the camera turns to a new target, or back to the resting aim, within
    /// `kSlowestPanDegPerSecond` and `kFastestPanDegPerSecond`. The zoom's speed changes in proportion.
    double panDegPerSecond = kPanDegPerSecond;
};

/// Whether this frame's aim is on the target.
enum class TargetState {
    /// The intent has no target.
    None,
    /// The target was found and the camera aims at it.
    Tracking,
    /// The sim has no aircraft with the target's callsign.
    NotFound,
    /// The sim gave the target a position that isn't a finite number. The rig treats it as not
    /// found; the caller reports it.
    BadPosition,
};

/// What the camera shows this frame. Its position is the intent's.
struct Shot {
    Aim aim;
    double zoom;
    TargetState state;
    /// Metres in a straight line from the camera to the point the camera aims at: the target, or
    /// where it was last found. Nothing when the camera holds the resting aim.
    std::optional<double> rangeM;
    /// The target's type and size, as far as the sim knows them; empty with no target in sight.
    Airframe airframe;
    /// Where the target is on screen this frame: at the intent's nudge, or on its way there after a look
    /// key. Nothing without a target found, or until the camera has settled on it (`kSettledShare`).
    std::optional<Nudge> seenAt = std::nullopt;
    /// The target's height above sea level in metres, or where it was last found.
    std::optional<double> altM = std::nullopt;
    /// The camera has settled where it was last sent: on the target, or on the resting aim without one.
    /// False while it glides to another; look and zoom keys don't clear it.
    bool settled = false;
};

/// The per-frame core (ADR 0008 rule 2).
class Rig {
  public:
    /// `traffic` must outlive the rig, which keeps a reference to it.
    explicit Rig(Traffic& traffic) : traffic_(&traffic) {}

    /// This frame's shot. While the target is missing, the camera aims at where it was last found,
    /// from the intent's camera position. With no target, the camera holds the resting aim. With a
    /// target the sim hasn't found since it was selected, the camera slows to a stop where it is (the
    /// resting aim on the first frame), and the find below starts once the sim finds it.
    ///
    /// The camera moves as an operator would (issue #40). The aim turns towards the one wanted at up
    /// to `kPanDegPerSecond`, and the zoom changes by up to `kZoomRatePerSecond` a second; each takes
    /// `kSpeedUpSeconds` to reach full speed and to stop. A new target is found in three stages: the
    /// camera pulls back until the target is in view (`kFindInViewShare`), but no wider than `kFindZoom`
    /// or the view's own zoom, turning no faster than
    /// `kDriftDegPerSecond`, swings across at that zoom, then pushes in once within `kPushInDeg`. A
    /// frame over `kZoomEaseGap` after the last, or with the camera moved, cuts: aim and zoom are set
    /// at once.
    ///
    /// Those are the speeds at `kPanDegPerSecond`, and `Intent::panDegPerSecond` scales them all; speeding
    /// up and stopping still take `kSpeedUpSeconds` at most. A slower one is only for going to a new target:
    /// the camera keeps up with the target it is on as usual.
    ///
    /// With `Intent::cutToTarget`, the camera cuts to a new target too, as soon as the sim finds it, and
    /// back to the resting aim. Look keys and the zoom still glide.
    Shot step(const Intent& intent, Clock::time_point now);

    /// The shot `seconds` after the last `step`, if the intent stays the same and the target flies on. A
    /// label takes a while to be drawn, and has to be where the aircraft is in the view by then. It is
    /// settled when the last shot was.
    Shot soon(const Intent& intent, double seconds) const;

  private:
    struct LastSeen {
        Callsign target;
        GeoPoint position;
        Airframe airframe;
        // Metres a second.
        Enu velocity{};
    };

    struct LastZoom {
        double zoom;
        // How fast the zoom is changing, in natural log of the zoom a second.
        double rate;
        Clock::time_point at;
    };

    // How fast the camera moves, as multiples of the constants above.
    struct Speeds {
        double top;
        double accelScale;
    };
    // `rangeM` as in `Shot`.
    Speeds speedsFor(const Intent& intent, std::optional<double> rangeM) const;

    enum class Finding { No, PullingBack, Swinging };

    // Where the camera wants to look this frame, at the zoom it wants, before the operator moves.
    Shot wanted(const Intent& intent, Clock::time_point now);
    double eased(double wanted, Speeds speeds, Clock::time_point now);
    Aim glided(Aim wanted, double topDegPerSecond, double accelDegPerSecond2, double seconds);
    // `accelScale` as in `Speeds`.
    Aim stoppingAim(double accelScale) const;
    double stoppingZoom(double accelScale) const;

    // The camera's last aim, and how fast it was turning, in degrees a second.
    struct Motion {
        Aim aim;
        double headingRate;
        double pitchRate;
        Clock::time_point at;
        GeoPoint camera;
    };

    Traffic* traffic_;
    std::optional<LastSeen> lastSeen_;
    std::optional<LastZoom> lastZoom_;
    std::optional<Motion> motion_;
    std::optional<Callsign> lastTarget_;
    // How long the last frame took, for `soon`: within these, so that it takes few steps, and short ones.
    static constexpr double kLeastFrameSeconds = 0.004, kMostFrameSeconds = 0.05;
    double frameSeconds_ = 0.016;
    Finding finding_ = Finding::No;
    double findZoom_ = kFindZoom;
    // A new target was selected, and the find starts once the sim finds it.
    bool findPending_ = false;
    Clock::time_point findPendingSince_{};
    // When the target last changed, or the sim found it.
    Clock::time_point targetSince_{};
    // Where the camera stops while the sim hasn't found the target.
    struct Hold {
        Aim aim;
        double zoom;
    };
    std::optional<Hold> hold_;
    // The camera has settled on `lastTarget_`, or on the resting aim; and how far off the middle of the
    // view the aim it wants was in the last frame.
    bool settled_ = false;
    std::optional<Nudge> lastOff_;

    bool settling(const Intent& intent, std::optional<Nudge> off, double framedZoom, double seconds,
                  Clock::time_point now) const;
};

}  // namespace spyglass::rig
