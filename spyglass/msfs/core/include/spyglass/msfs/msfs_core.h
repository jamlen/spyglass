#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/protocol/messages.h"
#include "spyglass/rig/rig.h"
#include "spyglass/session/ownership.h"
#include "spyglass/sim/keys.h"
#include "spyglass/sim/neighbours.h"
#include "spyglass/sim/report.h"

/// MSFS's side of the app (ADR 0008 rule 4), free of SimConnect so it is tested on the host. The
/// SimConnect adapter feeds it the controller's intents and the sim's messages, and makes the calls it
/// asks for. It plays the part the X-Plane plugin plays for X-Plane, in the app's own process.
namespace spyglass::msfs {

/// The clock the core is driven by.
using Clock = session::ownership::Clock;

/// The field of view taken as zoom 1, in radians: the spike's default (about 46°).
inline constexpr double kNormalFovRad = 0.8;
/// About 1.4°, auto-zoom's limit (`rig::kMaxAutoZoom`). MSFS's `Fov` is the vertical field of view.
inline constexpr double kMinFovRad = 0.025;
/// About 86°: wider distorts the edges badly.
inline constexpr double kMaxFovRad = 1.5;

/// The field of view for `zoom`, held within the limits above.
double fovFor(double zoom);

/// The zoom a field of view of `fovRad` gives.
double zoomFor(double fovRad);

/// How wide MSFS's view at `zoom` is, times the zoom, as a multiple of the distance: what
/// `rig::placeInView` takes. The zoom divides the angle of view, so a wide view takes in more than
/// `rig::kViewWidthPerRange` says, by a quarter at the widest; a tight one is as it says. Both count
/// the width as 1.6 times the picture's height.
double viewWidthPerRangeAt(double zoom);

/// A `CameraGet` reading as a view. The readback puts the heading in `Pbh.Bank` and the roll in
/// `Pbh.Heading` (ADR 0001 rule 4), and its pitch is positive down; this is the one place that undoes
/// both, so `pbhHeading` (the roll) is not taken.
protocol::View readbackView(rig::GeoPoint camera, double pbhPitch, double pbhBank, double fovRad);

/// Whether MSFS's `ATC ID` names `callsign`. FSLTL puts the VATSIM callsign there (spike finding 13);
/// letters and digits are compared, whatever the case.
bool atcIdMatches(std::string_view atcId, const rig::Callsign& callsign);

/// The ICAO type designator in MSFS's `ATC MODEL`: the value itself ("B77W", as FSLTL gives it), or
/// the code in a localisation key ("TT:ATCCOM.AC_MODEL_A320.0.text", as MSFS's own models give it).
/// Nothing unless it is 2 to 4 letters and digits.
std::optional<std::string> icaoTypeOf(std::string_view atcModel);

/// The type and size in MSFS's `ATC MODEL` and `WING SPAN`; the type's own span when MSFS's can't be right.
rig::Airframe airframeFor(double wingspanM, std::string_view atcModel);

/// How often to list the aircraft around the user while the target isn't found.
inline constexpr Clock::duration kScanEvery = std::chrono::seconds(2);
/// How long the followed aircraft may go without an update before it counts as gone.
inline constexpr Clock::duration kTargetStale = std::chrono::seconds(2);
/// How far around the user's aircraft (SimConnect measures from it, not the camera) to list aircraft,
/// in metres: about 21.6 NM, enough for an arrival on its STAR, since one closing in is followed at
/// any range (issue #11).
inline constexpr std::uint32_t kScanRadiusM = 40000;
/// The most aircraft in any direction in a report: as many as Spyglass's window takes.
inline constexpr std::size_t kMostNearby = 60;

/// The narrowest wingspan taken as real, in metres: a microlight's is about 8. A model may report 0.
inline constexpr double kMinSpanM = 5;
/// The widest wingspan taken as real, in metres: the An-225's is 88.
inline constexpr double kMaxSpanM = 100;

/// The aircraft MSFS reports, for the rig: the target is found in a listing by its ATC ID, then
/// followed every frame by its object id.
class Traffic final : public rig::Traffic {
  public:
    /// Look for `callsign`, or for nothing. A different one drops the aircraft followed so far.
    void want(std::optional<rig::Callsign> callsign);

    /// One aircraft from a listing, with MSFS's `WING SPAN`, `ATC MODEL` and true heading. A wingspan outside
    /// `kMinSpanM` to `kMaxSpanM` counts as unknown, and the type's is used instead. Returns whether it
    /// is the target.
    bool listed(std::uint32_t objectId, std::string_view atcId, rig::GeoPoint position, double wingspanM,
                std::string_view atcModel, double headingDeg);

    /// This frame's position and true heading of `objectId`.
    void moved(std::uint32_t objectId, rig::GeoPoint position, double headingDeg);

    /// The time, for staleness and scans.
    void at(Clock::time_point now) { now_ = now; }

    /// Forget the aircraft found, but keep looking for the target: object ids belong to one MSFS
    /// connection, and a new one may give the same id to another aircraft.
    void forget();
    /// The object to follow every frame, once the target is found.
    std::optional<std::uint32_t> followed() const;

    /// Whether to list the aircraft now. True at most every `kScanEvery`, while the target is wanted and
    /// not followed or gone stale.
    bool scanDue();

    /// The point to aim at on the target while it is fresh (`rig::aimOn`).
    std::optional<rig::GeoPoint> position(const rig::Callsign& callsign) override;

    /// The target's type and wingspan, once found.
    rig::Airframe airframe(const rig::Callsign& callsign) override;

  private:
    struct Found {
        std::uint32_t objectId;
        rig::GeoPoint position;
        double headingDeg;
        Clock::time_point at;
        rig::Airframe airframe;
    };

    bool fresh() const { return found_ && now_ - found_->at <= kTargetStale; }

    std::optional<rig::Callsign> wanted_;
    std::optional<Found> found_;
    std::optional<Clock::time_point> scannedAt_;
    Clock::time_point now_{};
};

/// A label takes about 0.1 s to MSFS's panel and back, and glides there. A listing comes every
/// `sim::kListEvery`.
inline constexpr sim::NeighbourTuning kNeighbourTuning{
    .stale = std::chrono::seconds(5), .leadSeconds = 0.12, .aimAboveSpan = 0};

/// A call to make to MSFS's camera.
enum class CameraCall {
    /// `SimConnect_CameraAcquire`.
    Acquire,
    /// `SimConnect_CameraRelease`.
    Release,
};

/// MSFS's `ZULU TIME`, `ZULU DAY OF MONTH`, `ZULU MONTH OF YEAR` and `ZULU YEAR` as a time, or nothing when
/// they aren't one.
std::optional<std::chrono::sys_seconds> simTime(double secondsOfDay, double day, double month, double year);

/// Where to put the camera this frame.
struct Pose {
    /// The camera's position, MSL.
    rig::GeoPoint camera;
    /// Where it looks.
    rig::Aim aim;
    /// 1 is normal.
    double zoom;
};

/// MSFS's side, between SimConnect messages. It runs the same ownership rules as the controller
/// (ADR 0001 rules 6–8, ADR 0010) to know when to send poses; the controller follows from its reports.
class Core {
  public:
    /// `traffic` must outlive the core.
    explicit Core(Traffic& traffic) : traffic_(traffic), rig_(traffic) {}

    /// The controller's intent. Returns the camera call to make. A hold without a view takes MSFS's
    /// camera where it is, so it waits for the first `simView`.
    std::optional<CameraCall> received(const protocol::Intent& intent);

    /// MSFS's camera status (`SIMCONNECT_RECV_CAMERA_STATUS`). Returns the camera call to make.
    std::optional<CameraCall> status(session::ownership::CameraAvailability availability);

    /// MSFS refused a camera call (`SIMCONNECT_EXCEPTION_CAMERA_API`).
    void rejected(Clock::time_point at);

    /// Where MSFS's camera is, from `CameraGet`.
    void simView(const protocol::View& view) { simView_ = view; }

    /// Time passed.
    void tick(Clock::time_point now);

    /// This frame's pose to send, if one is due: every frame while held, once a second while
    /// interrupted (ADR 0010).
    std::optional<Pose> frame(Clock::time_point now);

    /// The report for the controller. Its view is MSFS's camera, except while the camera is held: then
    /// it is the view held, since the camera's zoom is auto-zoom's and the app would take it for the
    /// view's own.
    sim::Report report() const;

    /// The time in the sim, or nothing when it isn't known.
    void time(std::optional<std::chrono::sys_seconds> utc) { time_ = utc; }

    /// The other aircraft near the camera, for the report.
    sim::Neighbours& neighbours() { return neighbours_; }

    /// One of Spyglass's look or zoom keys went down, or is still down (ADR 0012 rule 6). Counted only
    /// while the camera is held.
    void keyDown(sim::Key key, Clock::time_point now);

    /// The key was let go.
    void keyUp(sim::Key key) { keys_.up(key); }

    /// MSFS connected, or connected again: nothing from an earlier connection counts. Returns the
    /// camera call for the intent already received, so an acquire made before MSFS ran is carried out.
    std::optional<CameraCall> connected();
    /// The app is closing. Returns `Release` if the camera is held or asked for.
    std::optional<CameraCall> disable();

  private:
    std::optional<CameraCall> apply(const session::ownership::Event& event);

    Traffic& traffic_;
    sim::Neighbours neighbours_{kNeighbourTuning};
    std::optional<std::chrono::sys_seconds> time_;
    rig::Rig rig_;
    session::ownership::State state_ = session::ownership::Idle{};
    std::optional<protocol::Intent> intent_;
    std::optional<std::int64_t> servedId_;
    // The view to hold: the intent's, or MSFS's when taken without one.
    std::optional<protocol::View> view_;
    std::optional<protocol::View> simView_;
    std::optional<Clock::time_point> lastRejection_;
    std::optional<Clock::time_point> lastProbe_;
    std::optional<protocol::TargetReport> lastTarget_;
    std::optional<sim::Gaze> gaze_;
    sim::KeyCounter keys_;
};

}  // namespace spyglass::msfs
