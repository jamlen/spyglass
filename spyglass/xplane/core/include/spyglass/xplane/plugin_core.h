#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/label/look.h"
#include "spyglass/label/radar.h"
#include "spyglass/protocol/messages.h"
#include "spyglass/rig/rig.h"
#include "spyglass/sim/keys.h"
#include "spyglass/sim/neighbours.h"

/// The X-Plane plugin's logic (ADR 0008 rule 5, ADR 0011), free of XPLM so it is tested on the host.
/// The plugin's XPLM adapter feeds it intents, frames and time, and makes the camera calls it asks for.
namespace spyglass::xplane {

/// X-Plane's key flags and virtual key codes, as its key sniffer gives them (XPLMDefs.h), so the core
/// builds without the SDK.
inline constexpr int kControlFlag = 4;
inline constexpr int kDownFlag = 8;
inline constexpr int kUpFlag = 16;
inline constexpr int kVkPageUp = 0x21;
inline constexpr int kVkPageDown = 0x22;
inline constexpr int kVkLeft = 0x25;
inline constexpr int kVkUp = 0x26;
inline constexpr int kVkRight = 0x27;
inline constexpr int kVkDown = 0x28;

/// A look or zoom key going down (or repeating) or up.
struct SniffedKey {
    sim::Key key;
    bool down;
    bool operator==(const SniffedKey&) const = default;
};

/// What a key X-Plane's sniffer sees means to Spyglass: Ctrl with an arrow looks, Ctrl with Page Up or
/// Down zooms, the same keys as MSFS's (ADR 0012 rule 6). A release counts without Ctrl, which may be
/// let go first; anything else is X-Plane's.
std::optional<SniffedKey> sniffed(int virtualKey, int flags);

/// The clock the core is driven by.
using Clock = std::chrono::steady_clock;

/// How long the app may go quiet before the plugin lets go of the camera (ADR 0011 rule 7).
inline constexpr Clock::duration kAppSilence = std::chrono::seconds(3);

/// How many characters of a callsign X-Plane's TCAS `flight_id` holds.
inline constexpr std::size_t kFlightIdChars = 7;

/// Whether TCAS `flightId` names `callsign`. `flight_id` holds only `kFlightIdChars` characters, so a
/// longer callsign matches on its start.
bool flightIdMatches(std::string_view flightId, const rig::Callsign& callsign);

/// How far above a TCAS target's position to aim, as a share of its wingspan (`rig::kDefaultSpanM`
/// when unknown). In the PC tests of #34 xPilot's position for a 777 and an A380 was 2–4.5% of the
/// span below the middle of the fuselage; another A380's was under its wheels, so models differ.
inline constexpr double kAimAboveSpan = 0.04;

/// A TCAS target's type and size, from its `icao_type`.
rig::Airframe tcasAirframe(std::string_view icaoType);

/// The point to aim at for a TCAS target at `reported` heading `headingDeg`: `rig::aimOn`, raised by
/// `kAimAboveSpan`.
rig::GeoPoint aimPoint(rig::GeoPoint reported, std::optional<double> headingDeg, std::optional<double> spanM);

/// How wide X-Plane's view is at zoom 1, as a multiple of the distance, from its horizontal field of
/// view (`sim/graphics/view/field_of_view_deg`); nothing unless that is a number from 1 to 170.
std::optional<double> viewWidthPerRange(double fieldOfViewDeg);

/// A point in X-Plane's local OpenGL frame, in metres: `XPLMWorldToLocal`'s answer. Its axes are
/// fixed at X-Plane's reference point, which is not the camera: +x east, +y up and -z north there.
struct Local {
    double x, y, z;
};

/// Converts a position to X-Plane's local frame, as `XPLMWorldToLocal` does.
using ToLocal = std::function<Local(rig::GeoPoint)>;

/// How far along an aim `localAim` and `worldAim` follow it, in metres: far enough that the frames'
/// float and rounding errors are far under 0.01°.
inline constexpr double kReframeM = 1000;

/// `aim`, which the rig takes in the east-north-up frame at `camera`, as X-Plane's camera heading and
/// pitch, which are in its local frame. The two frames turn apart by about 0.5° for every 55 km between
/// the camera and X-Plane's reference point, near the user's aircraft. That is a sizeable share of the
/// view at auto-zoom's limit, so without this a followed aircraft sat off the middle of the view.
rig::Aim localAim(rig::GeoPoint camera, rig::Aim aim, const ToLocal& toLocal);

/// The inverse of `localAim`: X-Plane's camera heading and pitch, `local`, in the east-north-up frame
/// at `camera`.
rig::Aim worldAim(rig::GeoPoint camera, rig::Aim local, const ToLocal& toLocal);

/// X-Plane's 3-D view of one frame, for the labels.
struct Screen {
    /// `sim/graphics/view/world_matrix` and `projection_matrix_3d`, as OpenGL has them.
    std::array<float, 16> world, projection;
    /// The picture's size in the screen's own pixels.
    label::Pixels picture;
};

/// Where `at` is in the picture of `screen`, and how much of its width `spanM` fills there; nothing when it
/// is behind the camera. The view's width is the picture's.
std::optional<label::Spot> spotIn(const Screen& screen, Local at, double spanM);

/// One of X-Plane's TCAS targets.
struct TcasAircraft {
    /// Its Mode S id, which stays the same while it moves between TCAS slots.
    std::uint32_t modeS;
    std::string flightId, icaoType;
    rig::GeoPoint position;
    /// Its true heading, if X-Plane gives it.
    std::optional<double> headingDeg;
    /// Its height above the terrain, if asked for (`PluginCore::nearbyWanted`).
    std::optional<double> aboveGroundM = std::nullopt;
};

/// X-Plane lists its aircraft every frame, so one that isn't listed is soon gone. A label glides to
/// where it is reported until the next report, about `kOthersReportEvery` and a frame later.
inline constexpr sim::NeighbourTuning kNeighbourTuning{
    .stale = std::chrono::seconds(1), .leadSeconds = 0.06, .aimAboveSpan = kAimAboveSpan};

/// The most other aircraft in a report: more than there are labels (`label::kMostTags`), as some have no
/// room, and few enough for a datagram.
inline constexpr std::size_t kMostOthers = 40;

/// The most aircraft in any direction in a report of their own: as many as a datagram holds.
inline constexpr std::size_t kMostNearby = 50;
/// How often they are reported.
inline constexpr Clock::duration kNearbyReportEvery = std::chrono::seconds(1);

/// How often to report (ADR 0011 rule 5), and how often while the other aircraft are wanted: their labels
/// cross the picture, and the app redraws them this often.
inline constexpr Clock::duration kReportEvery = std::chrono::milliseconds(100);
inline constexpr Clock::duration kOthersReportEvery = std::chrono::milliseconds(50);

/// A call to make to X-Plane's camera.
enum class CameraCall {
    /// `XPLMControlCamera`, until the view changes.
    Take,
    /// `XPLMDontControlCamera`.
    Release,
};

/// Where to put the camera this frame. Its position is the held view's.
struct Pose {
    /// The camera's position, MSL.
    rig::GeoPoint camera;
    /// Where it looks.
    rig::Aim aim;
    /// 1 is normal.
    double zoom;
};

/// The plugin's state, between XPLM callbacks. Single-threaded: X-Plane calls back on its main thread.
class PluginCore {
  public:
    /// `traffic` must outlive the core.
    explicit PluginCore(rig::Traffic& traffic) : traffic_(traffic), rig_(traffic) {}

    /// The app sent `intent`; X-Plane's camera is at `xplaneView`. Returns the camera call to make.
    std::optional<CameraCall> received(const protocol::Intent& intent, const protocol::View& xplaneView,
                                       Clock::time_point now);

    /// X-Plane took the camera back: the user picked another view.
    void lost();

    /// Whether the app wants the other aircraft near the camera, which is held: `traffic` is then to be
    /// called before each `frame`.
    bool nearbyWanted() const { return holding_ && intent_ && intent_->nearbyNm; }
    bool trafficWanted() const { return othersWanted() || nearbyWanted(); }

    /// All of X-Plane's aircraft this frame, but the user's own.
    void traffic(const std::vector<TcasAircraft>& aircraft, Clock::time_point now);

    /// Whether the plugin can draw labels, which it tells the app: the app draws them itself otherwise.
    void drawsLabels(bool can) { drawsLabels_ = can; }

    /// The labels the app wants drawn, until the next.
    void received(protocol::XplaneLabels labels) { labels_ = std::move(labels); }

    /// Whether there may be labels to draw: `labels` is then to be called for each picture.
    bool labelsShown() const {
        return drawsLabels_ && holding_ && intent_ && labels_ && labels_->style &&
               (intent_->target || intent_->others);
    }

    /// The labels to draw over the picture of `screen`, taken after `frame`: the followed aircraft's first,
    /// then the nearest. None on an aircraft with no room for it, or while the camera moves to a new target.
    std::vector<label::Shown> labels(const Screen& screen, const ToLocal& toLocal, Clock::time_point now);

    /// How often to send a report now. The app needs the others less often when it doesn't draw their
    /// labels.
    Clock::duration reportEvery() const {
        return othersWanted() && !labelsShown() ? kOthersReportEvery : kReportEvery;
    }

    /// This frame's pose, while the camera is held. `viewWidthPerRange` is X-Plane's, for auto-zoom.
    Pose frame(Clock::time_point now, double viewWidthPerRange);

    /// Time passed. Returns `Release` if the app went quiet while the camera was held.
    std::optional<CameraCall> tick(Clock::time_point now);

    /// The report to send the app now. Each call has the next `seq`. Its view is X-Plane's camera,
    /// `xplaneView`, except while held: then it is the view held, since the camera's zoom is
    /// auto-zoom's and the app would take it for the view's own.
    protocol::XplaneState report(const protocol::View& xplaneView);

    /// The aircraft in any direction to send the app now, if it wants them: every `kNearbyReportEvery`.
    std::optional<protocol::XplaneNearby> nearbyReport(Clock::time_point now);

    /// A look or zoom key is down: just pressed, or repeating. Returns whether the plugin took it: it
    /// does while holding the camera (ADR 0012).
    bool keyDown(sim::Key key, Clock::time_point now);

    /// The key was let go.
    void keyUp(sim::Key key) { keys_.up(key); }

    /// The plugin is being disabled. Returns `Release` if the camera is held.
    std::optional<CameraCall> disable();

    /// Whether the plugin holds the camera.
    bool holding() const { return holding_; }

  private:
    struct Shot {
        std::string callsign;
        rig::Shot shot;
    };

    // They are wanted for their labels, and for the Stream Deck.
    bool othersWanted() const { return holding_ && intent_ && intent_->others; }
    // The other aircraft in front of the camera, as `intent_` asks for them.
    std::vector<sim::Neighbour> othersSeen() const;
    // Those in the view, for the report.
    protocol::OthersReport others() const;
    // What a label says of `callsign`'s flight, `type` its type in X-Plane. It refers to both and to
    // `labels_`.
    label::Flight flightOf(const std::string& callsign, const std::optional<std::string>& type) const;

    rig::Traffic& traffic_;
    rig::Rig rig_;
    sim::Neighbours neighbours_{kNeighbourTuning};
    // The zoom of the last frame.
    double shownZoom_ = 1;
    std::optional<protocol::Intent> intent_;
    std::optional<Clock::time_point> heardAt_;
    // The view to hold: the intent's, or X-Plane's when taken without one.
    std::optional<protocol::View> view_;
    bool holding_ = false;
    std::optional<std::int64_t> servedId_;
    std::optional<std::int64_t> lostId_;
    std::optional<Shot> lastShot_;
    std::optional<sim::Gaze> gaze_;
    std::int64_t seq_ = 0;
    std::optional<Clock::time_point> nearbySentAt_;
    sim::KeyCounter keys_;
    bool drawsLabels_ = false;
    std::optional<protocol::XplaneLabels> labels_;
    label::Trends trends_;
    label::Arranger arranger_;
};

}  // namespace spyglass::xplane
