#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/console/parse.h"
#include "spyglass/protocol/messages.h"

/// The EuroScope plugin's logic (ADR 0013 rule 7), free of the EuroScope SDK so it is tested on the
/// host. The adapter feeds it typed commands, clicks, the selected aircraft, the app's statuses and
/// time, sends what `outgoing` returns, and shows the lines it gives.
namespace spyglass::euroscope {

/// The most aircraft and the longest callsign `transmitting` passes on, as the schema allows.
inline constexpr std::size_t kMostTransmitting = 16;
inline constexpr std::size_t kLongestCallsign = 16;

/// The clock the core is driven by.
using Clock = std::chrono::steady_clock;

/// How long the app may go quiet before the plugin says Spyglass isn't running (ADR 0013 rule 6).
inline constexpr Clock::duration kAppSilence = std::chrono::seconds(3);

/// How long the app may stay unheard after the plugin loads before the plugin starts it (ADR 0013 rule 9).
/// A running app answers within a second.
inline constexpr Clock::duration kStartAppAfter = std::chrono::seconds(3);

/// The longest an unchanged request snapshot waits before it is sent again (ADR 0013 rule 2).
inline constexpr Clock::duration kRequestResend = std::chrono::seconds(1);

/// The longest gap between the plugin's timer ticks that isn't a stall. Above it, EuroScope paused its
/// thread, which sends nothing to Spyglass meanwhile; Spyglass drops the plugin's target after 5 s of
/// quiet (ADR 0013 rule 6).
inline constexpr Clock::duration kStallAfter = std::chrono::seconds(2);

/// Measures the gaps between the plugin's timer ticks, so the adapter can log EuroScope stalling.
class StallWatch {
  public:
    /// A timer tick at `now`: the gap since the previous one, if longer than `kStallAfter`.
    std::optional<Clock::duration> tick(Clock::time_point now);

  private:
    std::optional<Clock::time_point> last_;
};

/// What `.spyglass` alone answers.
std::string usage(console::ClickKey key);

/// What `.spyglass position import` and `position export` answer: their files are the app's.
inline constexpr const char* kShareInConsole =
    "Spyglass: position import and position export only work in Spyglass's own window";

/// What `.spyglass phone` answers: a stream of the radar screen must not show the code.
inline constexpr const char* kPhoneInSpyglass =
    "Spyglass: phone only works in Spyglass's own window, which shows the code to type";

/// What `.spyglass position undo` answers.
inline constexpr const char* kUndoInSpyglass = "Spyglass: position undo only works in Spyglass's own window";

/// What `.spyglass quit` answers: EuroScope doesn't close Spyglass.
inline constexpr const char* kQuitInConsole = "Spyglass: quit only works in Spyglass's own window";

/// What `.spyglass radar on` and `radar off` answer.
inline constexpr const char* kRadarOn = "radar on: the camera and saved views are drawn on the radar screen";
std::string radarOff(console::ClickKey key);

/// What `.spyglass click` answers once `key` is set.
std::string clickKeySet(console::ClickKey key);

/// The line `.spyglass help` starts with, before the commands EuroScope takes.
std::string helpIntro(console::ClickKey key);

/// How far along the view's heading `CameraMark::ahead` is: far enough to give the drawn line its direction.
inline constexpr double kAheadM = 1000;

/// The held camera as the radar screen shows it.
struct CameraMark {
    /// Where the camera is: latitude and longitude in degrees.
    double latDeg;
    double lonDeg;
    /// A point `kAheadM` along the view's heading from the camera.
    double aheadLatDeg;
    double aheadLonDeg;
    /// The aircraft followed, whose position the line points at instead when EuroScope knows it.
    std::optional<std::string> following;
};

/// A saved view as the radar screen shows it (issue #44).
struct ViewMark {
    /// Where the view's camera is, and a point `kAheadM` along its heading.
    double latDeg;
    double lonDeg;
    double aheadLatDeg;
    double aheadLonDeg;
    /// The view's airport and name, which a Ctrl+click on its mark loads.
    std::string icao;
    std::string name;
    /// The view's name, with its ICAO first when the views drawn are at more than one airport.
    std::string label;
    /// The held camera is at this view.
    bool active;
};

/// What a flight plan says, as EuroScope gives it; empty where it doesn't.
struct FlightPlan {
    std::string origin, destination, aircraftType;
    /// The wake turbulence category, or `?`.
    std::string wake{};
};

/// The plugin's state between EuroScope's callbacks. Single-threaded: EuroScope calls back on its main
/// thread, as does the mouse hook.
class PluginCore {
  public:
    /// Request ids start above `loadMs`, the load time in ms since the epoch, so a reloaded plugin's
    /// ids are new to the app. `drawsOnRadar` and `clickKey` are the `radar` and `click` settings
    /// kept from the last session. `processId` is EuroScope's, which every snapshot carries.
    explicit PluginCore(std::int64_t loadMs, bool drawsOnRadar = true,
                        console::ClickKey clickKey = console::ClickKey::Ctrl,
                        std::optional<std::int64_t> processId = std::nullopt);

    /// Whether the camera and saved views are drawn on the radar screen, which `.spyglass radar on|off`
    /// sets (ADR 0013 rule 10). The adapter keeps it for the next session.
    bool drawsOnRadar() const { return drawsOnRadar_; }

    /// The key that makes a left click pick an aircraft, which `.spyglass click` sets (ADR 0013 rule 12).
    /// The adapter keeps it for the next session. "Ctrl+click" below means a click with this key.
    console::ClickKey clickKey() const { return clickKey_; }

    /// A command typed in EuroScope at `now`. Nothing unless it is `.spyglass` (any case); otherwise the
    /// lines to show now, if any. The app's answer to a request comes later, through `received`.
    std::optional<std::vector<std::string>> command(std::string_view line, Clock::time_point now);

    /// A line typed in the plugin's own message tab at `now`, which EuroScope hands over as a private chat
    /// to the tab (spike finding P12): a command without `.spyglass`, or with it. Returns the lines to show.
    std::vector<std::string> typedInTab(std::string_view line, Clock::time_point now);

    /// The left button went down in one of EuroScope's windows, with the click key held or not. A
    /// press with it is a Ctrl+click; any other press cancels one not yet read.
    void leftPressed(bool keyHeld);

    /// The left button came up.
    void leftReleased();

    /// The click came down on the mark of the saved view `icao` `name`, with no aircraft under it. A
    /// Ctrl+click there loads the view, unless it also selects another aircraft.
    void clickedOnView(std::string_view icao, std::string_view name);

    /// The click came down on a saved view's mark with `callsign`'s aircraft under it, which the mark may
    /// have kept from EuroScope's selection. A Ctrl+click there reads that aircraft, not the selection.
    void clickedOnAircraft(std::string callsign);

    /// The aircraft EuroScope has selected now (nothing if none), read on each poll. The first poll after
    /// a Ctrl+click's release reads its aircraft (spike finding P11): following it is asked to stop
    /// (none), any other is asked to be tracked. A Ctrl+click on a saved view loads it instead. Returns the
    /// lines to show.
    std::vector<std::string> selected(const std::optional<std::string>& callsign);

    /// The app sent `status` at `now`. Returns the lines to show: that Spyglass is connected, if it wasn't
    /// heard, and the lines of a new message id, except in the first status after loading, which may
    /// repeat what was shown before.
    std::vector<std::string> received(const protocol::EsStatus& status, Clock::time_point now);

    /// The held camera to draw, from the app's last status; nothing while it isn't held, Spyglass isn't
    /// heard, or the radar screen isn't drawn on.
    std::optional<CameraMark> cameraMark(Clock::time_point now) const;

    /// The saved views near the camera to draw, from the app's last status; none once Spyglass isn't heard,
    /// or while the radar screen isn't drawn on.
    std::vector<ViewMark> viewMarks(Clock::time_point now) const;

    /// The aircraft the app says it follows, whose flight plan `flightPlan` takes, or nothing.
    const std::optional<std::string>& following() const { return following_; }

    /// The flight plan of the aircraft `following` names, or nothing if EuroScope has none. It goes to the
    /// app for the label (ADR 0015), at once when it changes; anything that isn't a code is left out.
    void flightPlan(const std::optional<FlightPlan>& plan);

    /// Whether the RDF plugin is loaded in this EuroScope: the voice client then tells it who transmits,
    /// which the adapter overhears (ADR 0023 rule 9).
    void rdfLoaded(bool loaded);

    /// The voice client told RDF who transmits now: callsigns with colons between, or nothing. The aircraft
    /// among them go to the app at once.
    void transmitting(std::string_view callsigns);

    /// Time passed: returns that Spyglass stopped answering, once, when it goes quiet.
    std::vector<std::string> tick(Clock::time_point now);

    /// Whether to start the app now: true once, when `kStartAppAfter` has passed since the first call and the
    /// app was never heard. An app closed later isn't started again, as the user closed it.
    bool startApp(Clock::time_point now);

    /// The snapshot to send now: at once after a new request, and at least every `kRequestResend`. It
    /// carries the request until the app answers it.
    std::optional<protocol::EsRequest> outgoing(Clock::time_point now);

  private:
    // `line` without `.spyglass`: what the command answers now.
    std::vector<std::string> run(std::string_view line, Clock::time_point now);
    // A new request, with a new id, to send at once.
    void request(protocol::EsCommand command);
    bool appHeard(Clock::time_point now) const;

    struct Click {
        bool released = false;
        // The selection when the button went down, which a click that selects an aircraft changes.
        std::optional<std::string> selectedBefore;
        std::optional<protocol::EsCommand> loadView;
        std::optional<std::string> aircraft;
    };
    // What a released Ctrl+click asks, now that `callsign` is selected.
    std::vector<std::string> ctrlClicked(const Click& click, const std::optional<std::string>& callsign);

    std::int64_t requestId_;
    std::optional<std::int64_t> processId_;
    bool drawsOnRadar_;
    console::ClickKey clickKey_;
    std::optional<protocol::EsCommand> pending_;
    bool sendNow_ = true;
    std::int64_t seq_ = 0;
    std::optional<Clock::time_point> sentAt_;
    std::optional<Click> click_;
    std::optional<std::string> selected_;
    std::optional<Clock::time_point> appHeardAt_;
    std::optional<Clock::time_point> firstLookAt_;
    bool startAsked_ = false;
    bool connected_ = false;
    std::optional<std::int64_t> messageId_;
    std::optional<std::string> following_;
    std::optional<protocol::EsCamera> camera_;
    std::vector<protocol::EsSavedView> views_;
    std::optional<protocol::EsFlight> flight_;
    // Nothing while RDF isn't loaded.
    std::optional<std::vector<std::string>> transmitting_;
};

}  // namespace spyglass::euroscope
