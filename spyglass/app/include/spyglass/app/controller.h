#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "spyglass/app/phones.h"
#include "spyglass/console/parse.h"
#include "spyglass/label/label.h"
#include "spyglass/label/radar.h"
#include "spyglass/label/sun.h"
#include "spyglass/protocol/messages.h"
#include "spyglass/session/ownership.h"
#include "spyglass/session/saved_views.h"
#include "spyglass/session/session.h"
#include "spyglass/session/voices.h"
#include "spyglass/sim/report.h"
#include "spyglass/vatsim/plans.h"

namespace spyglass::app {

/// The clock the controller is driven by.
using Clock = session::ownership::Clock;

/// How long the plugin may go quiet before it counts as gone (ADR 0011 rule 7).
inline constexpr Clock::duration kPluginSilence = std::chrono::seconds(3);

/// The longest an unchanged intent waits before it is sent again (ADR 0011 rule 2).
inline constexpr Clock::duration kIntentResend = std::chrono::seconds(1);

/// How long the EuroScope plugin may go quiet before it counts as gone (ADR 0013 rule 6). EuroScope
/// pauses its thread, and so the plugin, for about 4 s at times.
inline constexpr Clock::duration kEuroScopeSilence = std::chrono::seconds(5);

/// Which EuroScope plugin, when several EuroScopes run at once: the UDP port it sends from.
using EsPlugin = std::uint16_t;

/// The longest an unchanged status waits before it is sent to EuroScope again (ADR 0013 rule 5).
inline constexpr Clock::duration kEsStatusResend = std::chrono::seconds(1);

/// The shortest gap between statuses that change only the aircraft followed or the request answered. New
/// lines are sent at once.
inline constexpr Clock::duration kEsStatusEvery = std::chrono::milliseconds(250);

/// How long the browser extension may go quiet before it counts as gone (ADR 0014 rule 7).
inline constexpr Clock::duration kBrowserSilence = std::chrono::seconds(3);

/// The longest an unchanged status waits before it is sent to the browser again (ADR 0014 rule 3).
inline constexpr Clock::duration kBrowserStatusResend = std::chrono::seconds(1);

/// The shortest gap between statuses sent to the browser.
inline constexpr Clock::duration kBrowserStatusEvery = std::chrono::milliseconds(50);

/// How long the browser is told the answer to a request from its menu.
inline constexpr Clock::duration kBrowserAnswerFor = std::chrono::seconds(10);

/// Which of the plugins for controllers with keys is speaking: Elgato's Stream Deck, or the ones Mirabox's
/// software runs, SOOMFON's among them. Both can be connected at once (ADR 0022 rule 2).
enum class DeckKind { StreamDeck, StreamDock };

/// How long the Stream Deck plugin may go quiet before it counts as gone, the longest an unchanged status
/// waits before it is sent to it again, and the shortest gap between statuses: Elgato asks plugins to change
/// a key at most ten times a second (ADR 0022).
inline constexpr Clock::duration kDeckSilence = std::chrono::seconds(3);
inline constexpr Clock::duration kDeckStatusResend = std::chrono::seconds(1);
inline constexpr Clock::duration kDeckStatusEvery = std::chrono::milliseconds(100);
/// The shortest gap between the states sent to Spyglass's window (ADR 0021 rule 4).
inline constexpr Clock::duration kUiStateEvery = std::chrono::milliseconds(100);
/// How often the window is told where the aircraft nearby are.
inline constexpr Clock::duration kUiNearbyEvery = std::chrono::seconds(1);
/// How far from the camera aircraft are listed, in nautical miles, unless the window's map shows more.
inline constexpr double kNearbyNm = 10;
/// The map's edge, in times its range (ADR 0021 rule 8); and how many ranges it has, and from where to where.
inline constexpr double kMapReach = 1.5;
inline constexpr std::size_t kMapRanges = 4;
inline constexpr double kShortestMapNm = 0.5, kLongestMapNm = 40;
/// The most aircraft a deck or the window is told of: the schema's limit.
inline constexpr std::size_t kDeckMaxNearby = 60;

/// The most saved views the browser is told of: the schema's limit.
inline constexpr std::size_t kBrowserMaxViews = 200;

/// The most lines one status carries: the schema's limit.
inline constexpr std::size_t kEsMaxLines = 20;

/// How near the camera a saved view must be for EuroScope to draw it, and how many it draws: the schema's
/// limit, which keeps a status within one datagram.
inline constexpr double kEsViewsWithinM = 15000;
inline constexpr std::size_t kEsMaxViews = 16;

/// How near the held camera must be to a saved view to be at it, for EuroScope to mark the view active.
inline constexpr double kAtViewM = 5;

/// How long a command waits for the plugin to confirm it before the user is told it didn't.
inline constexpr Clock::duration kConfirmWait = std::chrono::seconds(5);

/// How far one look key press turns the held view, in degrees.
inline constexpr double kLookStepDeg = 2;
/// How much one zoom key press zooms the held view.
inline constexpr double kZoomStep = 1.1;
/// The widest the zoom keys take the held view. Both sims' own views go under zoom 1.
inline constexpr double kMinViewZoom = 0.5;
/// How far one look key press moves the followed aircraft on screen, in shares of the view's width.
inline constexpr double kNudgeStep = 0.02;
/// The furthest the look keys move the followed aircraft: its centre on the view's edge.
inline constexpr double kMaxNudge = 0.5;

/// An X-Plane plugin report, as the controller takes it.
sim::Report fromXplane(const protocol::XplaneState& state);

/// Where a `uiRequest` comes from.
enum class UiFrom {
    /// Spyglass's own window.
    Window,
    /// A phone or tablet, which isn't let do everything (ADR 0024 rule 7).
    Phone,
};

/// The app's core: console commands and the sims' reports in, intents and console lines out. Every command
/// answers with at least one line, and changes the user didn't make come back as notices (issue #19). A
/// command that needs the sim is answered once its `appliedSeq` shows it took effect (ADR 0011 rule 6).
/// Single-threaded, and never reads the clock: every call is given the time.
class Controller {
  public:
    /// Targets beyond `range` are dropped (issue #11). Acquire ids are raised from `lastAcquireId`:
    /// main starts each run from the clock, so a plugin still holding for the last run never takes a
    /// new run's id for one it served (ADR 0011, consequences). `idleSim` is the one used while the
    /// X-Plane plugin is silent: X-Plane itself where there is no MSFS (ADR 0016 rule 2).
    explicit Controller(session::Range range, std::int64_t lastAcquireId = 0,
                        sim::Sim idleSim = sim::Sim::Msfs);

    /// Carries out `command`, and returns what to show for it now. `position import` and `position export`
    /// need files, so `carryOut` (share_views.h) does those.
    std::vector<std::string> command(const console::Command& command, Clock::time_point now);

    /// Takes in the X-Plane plugin's report, and returns the notices it causes.
    std::vector<std::string> received(const protocol::XplaneState& state, Clock::time_point now);

    /// X-Plane's plugin said which aircraft are near the camera.
    void received(const protocol::XplaneNearby& nearby);

    /// Takes in a report from `from`, and returns the notices it causes. MSFS is used until the X-Plane
    /// plugin answers; then X-Plane is, until the plugin goes quiet. Reports from the other sim only keep
    /// it counted as connected.
    std::vector<std::string> received(sim::Sim from, const sim::Report& report, Clock::time_point now);

    /// Takes in the snapshot of the EuroScope plugin `from`, and carries out its request unless that id was
    /// the last carried out for it (ADR 0013 rule 3). Returns what to show in the console; the answer also
    /// goes to that plugin.
    std::vector<std::string> received(const protocol::EsRequest& request, Clock::time_point now,
                                      EsPlugin from = 0);

    /// Takes in the browser extension's selection (ADR 0014 rules 4 and 5): a new callsign is followed, none
    /// stops following the aircraft the browser chose, and a repeat or an unreadable page changes nothing.
    /// Returns what to show in the console.
    std::vector<std::string> received(const protocol::BrowserSelection& selection, Clock::time_point now);

    /// Carries out what the user chose in the browser extension's menu (ADR 0014 rule 11). Returns what to
    /// show in the console; the answer also goes to the browser.
    std::vector<std::string> received(const protocol::BrowserRequest& request, Clock::time_point now);

    /// The browser extension's connection closed: its target goes with it (ADR 0009). Returns what to show:
    /// nothing if it had none, as the extension also disconnects when its menu closes.
    std::vector<std::string> browserClosed();

    /// The status to send the browser extension now, if it was heard: on a change, at most every
    /// `kBrowserStatusEvery`, and after `kBrowserStatusResend` unchanged (ADR 0014 rule 3).
    std::optional<protocol::BrowserStatus> browserStatus(Clock::time_point now);

    /// Carries out what was pressed on the Stream Deck (ADR 0022). Returns what to show in the console.
    std::vector<std::string> received(const protocol::DeckRequest& request, Clock::time_point now,
                                      DeckKind from = DeckKind::StreamDeck);

    /// The plugin's connection closed. What it chose stays.
    void deckClosed(DeckKind which);

    /// The status to send the Stream Deck plugins now, if one was heard: on a change, at most every
    /// `kDeckStatusEvery`, and after `kDeckStatusResend` unchanged.
    std::optional<protocol::DeckStatus> deckStatus(Clock::time_point now);

    /// Whether to listen to TrackAudio: `voice` is on (ADR 0023).
    bool voiceWanted() const { return voice_; }

    /// Whether TrackAudio is connected, once known. Returns what to show when that changes where `voice`
    /// hears who transmits.
    std::vector<std::string> trackAudio(std::optional<bool> connected);

    /// An aircraft started or ended a transmission. `tick` moves the camera.
    void received(const session::Transmission& t, Clock::time_point now);

    /// Time passed: returns the notices for a sim, the EuroScope plugin or the browser that went quiet, or a
    /// command the sim never confirmed.
    std::vector<std::string> tick(Clock::time_point now);

    /// The EuroScope plugins heard, each to be sent its own `esStatus`.
    std::vector<EsPlugin> euroScopes() const;

    /// The status to send the EuroScope plugin `to` now, if it was heard (ADR 0013 rules 4 and 5): at once
    /// with new lines (answers to its requests, and every notice), after `kEsStatusEvery` when only the
    /// rest (the aircraft followed, the answered id, the held camera) changed, and after `kEsStatusResend`
    /// unchanged. Each `messageId` carries its lines until the next; ids start above the run's
    /// `lastAcquireId`, so a restarted app's are new to the plugin.
    std::optional<protocol::EsStatus> esStatus(Clock::time_point now, EsPlugin to = 0);

    /// The intent to send now, if it changed or `kIntentResend` passed since it was last sent.
    std::optional<protocol::Intent> outgoing(Clock::time_point now);

    /// The named views saved by earlier runs (issue #44), and the `cinematic`, `range` and
    /// `voice <seconds>` settings. Returns what to show.
    std::vector<std::string> load(const protocol::SavedViews& saved);

    /// Adds the views someone shared (ADR 0020), changing none of the user's own. Returns what to show.
    std::vector<std::string> importViews(const protocol::SavedViews& shared);

    /// The views `wanted` names, to share, without the user's settings; or why there are none.
    std::variant<protocol::SavedViews, std::string> viewsToShare(const console::ExportViews& wanted) const;

    /// Every named view and the settings `load` takes, if they changed since `viewsSaved`.
    std::optional<protocol::SavedViews> viewsToSave() const;

    /// What `viewsToSave` returned was written: it isn't offered again until one changes. A failed
    /// write isn't marked, so it is offered again.
    void viewsSaved() { viewsChanged_ = false; }

    /// The card to show on the followed aircraft now (ADR 0015): nothing while the labels are off or in the
    /// radar style, or unless the camera is held and the sim shows the aircraft.
    std::optional<label::Label> label() const;

    /// Whether there may be labels to show: they are on, and the camera is held.
    bool labelsWanted() const;

    /// Whether other aircraft near the camera are to have a label too, not only the one followed.
    bool labelsOthers() const {
        return label_ == console::LabelMode::All || label_ == console::LabelMode::Active;
    }

    /// What to show when `labelsOthers` starts to go without them: the X-Plane plugin is too old to report
    /// the other aircraft.
    std::vector<std::string> labelsMissing();

    /// Whether the labels are dark: at night where the camera is, or as set. `now` is the real time, taken
    /// for the sim's when the sim doesn't say.
    bool labelsNight(label::Utc now) const;

    /// Whether the sim is to look for the other aircraft near the camera: for `labelsOthers`, while it is
    /// held.
    bool neighboursWanted() const;

    /// Whether Spyglass's window is to be open (`ui on`): not once it failed, until asked for again.
    bool uiWanted() const { return uiOn_ && !uiFailed_; }
    /// The window couldn't open, or stopped. Returns what to show.
    std::vector<std::string> uiFailed(const std::string& why);
    /// What to show once phones can't be served, if that is new.
    std::vector<std::string> phoneFailed(Clock::time_point now);
    /// What was last asked for, "on" or "off", to keep between runs.
    std::string uiSetting() const { return uiOn_ ? "on" : "off"; }
    /// Takes it from the run before. Anything but "on" is off.
    void restoreUi(const std::string& setting) { uiOn_ = setting == "on"; }

    /// Whether Spyglass's window shows, or a phone or tablet does, and so wants `uiState`: once another does,
    /// a whole one.
    void windowShown(bool window, bool phone = false);

    /// What `phone` asks for phones and tablets (ADR 0024). It outlives the controller.
    void usePhones(Phones& phones) { phones_ = &phones; }

    /// Carries out what the user chose in the window (ADR 0021 rule 4). Returns what to show in the console;
    /// the answer also goes to the window.
    std::vector<std::string> received(const protocol::UiRequest& request, Clock::time_point now,
                                      UiFrom from = UiFrom::Window);

    /// Gives an aircraft's flight plan from VATSIM's data, or null.
    using PlanOf = std::function<const vatsim::Plan*(const std::string& callsign)>;

    /// The state to send the window now: on a change, at most every `kUiStateEvery`, while it shows.
    std::optional<protocol::UiState> uiState(Clock::time_point now, const PlanOf& plan = {});

    /// Whether the sim is to look for the aircraft near the camera in any direction: while the camera is held
    /// and the Stream Deck or the window shows them.
    bool nearbyWanted() const;

    /// How far from the camera to look for them, in nautical miles; nothing while they aren't wanted.
    std::optional<double> nearbyNm() const;

    /// The window's map, as in "1 3 5 10 3 shown", to keep between runs: its ranges, the one picked, and
    /// whether it shows.
    std::string mapSettings() const;
    /// Takes them from the run before. What isn't as `mapSettings` writes it is left out.
    void restoreMap(const std::string& settings);

    /// The window's colours, as in "dark", to keep between runs.
    std::string themeSetting() const;
    /// Takes them from the run before. What isn't as `themeSetting` writes it is left out.
    void restoreTheme(const std::string& setting);

    /// Whether the window shows aircraft near the camera, and so their routes from VATSIM's data.
    bool routesWanted() const;

    /// The tags to show on the other aircraft near the camera, nearest first: none in the radar style, or
    /// unless `labelsOthers` and the camera is held.
    std::vector<label::Tag> tags(const PlanOf& plan) const;

    /// Whether the labels are a controller's, given by `radarTags`, and not `label` and `tags`.
    bool labelsRadar() const { return style_ == console::LabelStyle::Radar; }

    /// The labels' style, which aircraft have one, and their look, as in "radar all night", to keep between
    /// runs, and the ones kept: a word that is none of them is ignored. The style is first, as 0.2.1 and
    /// earlier read only that.
    std::string labelSettings() const;
    void restoreLabels(const std::string& settings);

    /// The boxes to show in the radar style, on the same aircraft as `label` and `tags`: the one followed
    /// first, then the nearest.
    std::vector<label::RadarTag> radarTags(const PlanOf& plan) const;

    /// Whether X-Plane is the sim in use and its plugin draws the labels in X-Plane's picture (ADR 0015 rule
    /// 15): then there is nothing to draw here.
    bool xplaneDrawsLabels() const { return active_ == sim::Sim::XPlane && pluginDrawsLabels_; }

    /// The labels for X-Plane's plugin to draw now, if it does and they changed or `kIntentResend` passed
    /// since they were last sent. Dark for `night`.
    std::optional<protocol::XplaneLabels> xplaneLabels(const PlanOf& plan, bool night, Clock::time_point now);

    /// The aircraft whose route the label needs and EuroScope doesn't give, to look up in VATSIM's data.
    /// Nothing while neither the label nor the window shows it, so nothing is downloaded for it.
    std::optional<std::string> planWanted() const;

    /// What VATSIM's data says of the aircraft `planWanted` named.
    void planAnswered(std::string callsign, vatsim::Answer answer);

    /// The sim in use.
    sim::Sim activeSim() const { return active_; }

    /// What to send `sim` for `intent` from `outgoing`: the sim in use gets it as it is; the other gets
    /// it without the camera or a target, which keeps the X-Plane plugin answering (so X-Plane is
    /// noticed) and makes MSFS let go of its camera.
    protocol::Intent intentFor(sim::Sim sim, protocol::Intent intent) const;

    /// `quit` was typed. The app sends one last `outgoing` (which releases the camera) and exits.
    bool quitting() const { return quitting_; }

  private:
    enum class Awaiting { Acquire, Release, Move, Track, Clear, AutoZoom, Cinematic };

    struct Pending {
        Awaiting what;
        std::int64_t seq;
        Clock::time_point deadline;
    };

    std::vector<std::string> acquire(const std::optional<console::ViewRef>& view, Clock::time_point now);
    /// What the camera shows now, as `saveView` saves it.
    std::optional<session::View> shownView() const;
    /// `ref`, by a name for where the camera is if the Stream Deck only numbered it.
    console::ViewRef namedByPlace(console::ViewRef ref) const;
    std::vector<std::string> saveView(const console::ViewRef& ref);
    std::vector<std::string> loadView(const console::ViewRef& ref, Clock::time_point now);
    std::vector<std::string> listViews(const std::optional<session::Icao>& typed) const;
    std::vector<std::string> defaultView(const console::ViewRef& ref);
    std::vector<std::string> deleteView(const console::ViewRef& ref);
    std::vector<std::string> undeleteView();
    void setMap(const protocol::UiMap& map, std::vector<std::string>& out);
    struct Found {
        session::Icao icao;
        session::View view;
    };
    // The saved view `ref` names, or why there is none, naming `command` as it would be typed.
    std::variant<Found, std::string> lookUp(const console::ViewRef& ref, const char* command) const;
    // Where the camera is: the held view's, else the sim's.
    std::optional<rig::GeoPoint> cameraPoint() const;
    // The airport a command means (issue #44): the one typed, else the last named, else the only one
    // with views near the camera.
    std::optional<session::Icao> airport(const std::optional<session::Icao>& typed) const;
    // The airport the camera is at (ADR 0022 rule 6): unlike `airport`, never one named before the camera
    // went elsewhere.
    std::optional<session::Icao> airportAtCamera() const;
    // What `airport` gives when none is typed, and why, for `status`.
    std::string airportText() const;
    // Moves the camera to `view`, and returns what to show now.
    std::vector<std::string> moveTo(const session::View& view, Clock::time_point now);
    std::vector<std::string> release(Clock::time_point now);
    std::vector<std::string> position(const console::Position& p, Clock::time_point now);
    std::vector<std::string> track(const rig::Callsign& callsign, session::Source source,
                                   Clock::time_point now);
    std::vector<std::string> clearTarget(session::Source source, Clock::time_point now);
    std::vector<std::string> carryOut(const protocol::EsCommand& request, Clock::time_point now);
    std::vector<std::string> heardFrom(sim::Sim from, const sim::Report& report, Clock::time_point now);
    std::vector<std::string> ticked(Clock::time_point now);
    // The last EuroScope plugin went quiet: EuroScope's target goes with it (ADR 0009).
    std::string euroScopeGone();
    // The saved views to offer in the browser's menu, those of the airport in context first.
    std::vector<protocol::BrowserSavedView> browserViews() const;
    // The held camera, for the browser to draw.
    std::optional<protocol::BrowserCameraAt> browserCamera() const;
    // The saved view the held camera is at.
    std::optional<protocol::BrowserView> viewHeld() const;
    // Why the camera isn't following the browser's aircraft; nothing while it is.
    std::optional<std::string> browserReason() const;
    // Stops following the aircraft `source` chose and returns its callsign; nothing if it chose none.
    std::optional<std::string> dropTargetOf(session::Source source);
    // The held camera, for EuroScope to draw; nothing while not held.
    std::optional<protocol::EsCamera> esCamera() const;
    // The saved views near the camera, nearest first, for EuroScope to draw; nothing with none near.
    std::optional<std::vector<protocol::EsSavedView>> esViews() const;
    // Queues `lines` for every EuroScope plugin heard.
    void tellEuroScope(const std::vector<std::string>& lines);
    std::vector<std::string> autoZoom(console::AutoZoomMode mode, Clock::time_point now);
    std::vector<std::string> setRange(session::Range range);
    std::vector<std::string> ui(bool on);
    std::vector<std::string> phone(console::Phone::Ask ask, Clock::time_point now);
    std::optional<protocol::UiPhone> phoneNow(Clock::time_point now);
    // Something shows the state: the window, or a phone or tablet.
    bool uiShown() const { return windowShown_ || phoneShown_; }
    std::vector<std::string> cinematic(const console::Cinematic& wanted, Clock::time_point now);
    std::vector<std::string> setVoice(const console::Voice& wanted);
    std::string voiceText() const;
    // Where `voice` hears who transmits: TrackAudio, or RDF while that isn't connected.
    enum class VoiceFrom { Unknown, Nowhere, TrackAudio, Rdf };
    VoiceFrom voiceFrom() const;
    // What to show if that changed since it was last told.
    std::vector<std::string> voiceFromChanged();
    // The aircraft the user chose while `voice` is on, which the camera stays with until they stop.
    std::optional<rig::Callsign> voiceWaitsFor() const;
    // Whether `voice` may go to `callsign`: it is near the camera.
    bool voiceCanSee(const rig::Callsign& callsign) const;
    // Goes to whoever is transmitting, if the camera is to move. Returns what to show in the console only.
    std::vector<std::string> followVoice(Clock::time_point now);
    std::vector<std::string> showLabel(console::LabelMode mode);
    std::vector<std::string> setLook(console::LabelLook look);
    std::vector<std::string> setStyle(console::LabelStyle style);
    std::string labelText() const;
    // The followed aircraft as the sim shows it, if it is to have a label.
    const protocol::TargetReport* labelled() const;
    // What is known of the followed aircraft's flight, `t`; it refers to this controller's own.
    label::Flight flightOf(const protocol::TargetReport& t) const;
    // The other aircraft to label, nearest first.
    std::vector<const sim::Neighbour*> othersLabelled() const;
    std::vector<std::string> status(Clock::time_point now) const;
    std::vector<std::string> reset();

    // Applies key presses counted since the last report (ADR 0012 rule 5).
    // `shownZoom`: the zoom the sim last showed the target at, if it said.
    void press(const protocol::Keys& presses, std::optional<double> shownZoom, std::vector<std::string>& out);
    // Moves the held view; its zoom by `zoomBy` from `fromZoom`, or from its own.
    void moveView(double headingByDeg, double pitchByDeg, double zoomBy, std::vector<std::string>& out,
                  std::optional<double> fromZoom = std::nullopt);
    // The share of the width auto-zoom fills, or nothing when it is off.
    std::optional<double> share() const;
    protocol::Nudge nudge() const;
    std::string framingText() const;

    void apply(const session::ownership::Event& event, std::vector<std::string>& out);
    struct Heard {
        std::optional<Clock::time_point> at;
        bool alive = false;
        // The key counts last reported.
        protocol::Keys keys{};
    };

    void confirm(const sim::Report& state, std::vector<std::string>& out);
    void checkRange(const sim::Report& state, Clock::time_point now, std::vector<std::string>& out);
    void noticeTargetChange(const sim::Report& state, std::vector<std::string>& out);
    void switchToXPlane(std::vector<std::string>& out);
    // The active sim went quiet.
    void gone(std::vector<std::string>& out);
    Heard& heard(sim::Sim s) { return heard_[static_cast<std::size_t>(s)]; }
    bool alive() const { return heard_[static_cast<std::size_t>(active_)].alive; }
    bool holding() const;
    std::string rangeText() const;
    // Rebuilds the intent; a change raises `seq`.
    void refresh();
    void await(Awaiting what, Clock::time_point now);

    session::Range range_;
    // Whether the user wants the window, and whether it couldn't open since they last said so.
    bool uiOn_ = false, uiFailed_ = false;
    session::Session session_;
    session::ownership::State ownership_ = session::ownership::Idle{};
    std::int64_t acquireId_ = 0;
    protocol::Intent intent_;
    std::optional<std::int64_t> sentSeq_;
    Clock::time_point sentAt_{};
    std::optional<Pending> pending_;
    sim::Sim idleSim_;
    sim::Sim active_ = idleSim_;
    std::array<Heard, 2> heard_{};
    std::optional<protocol::View> simView_;
    std::optional<sim::Gaze> gaze_;
    std::optional<Clock::time_point> seenRejection_;
    std::optional<protocol::TargetReport> lastTarget_;
    // The named views (issue #44), whether they changed since last written, and the airport last named.
    session::SavedViews views_;
    bool viewsChanged_ = false;
    std::optional<session::Icao> lastAirport_;
    bool quitting_ = false;
    console::AutoZoomMode autoZoom_ = console::AutoZoomMode::Off;
    // The camera swings to a new target, instead of cutting to it.
    bool cinematic_ = true;
    // The fastest it swings there.
    double panDegPerSecond_ = rig::kPanDegPerSecond;
    // Off until asked for: xPilot already tags aircraft in X-Plane.
    console::LabelMode label_ = console::LabelMode::Off;
    console::LabelLook look_ = console::LabelLook::Auto;
    console::LabelStyle style_ = console::LabelStyle::Card;
    // Which aircraft climb, for the radar style.
    label::Trends trends_;
    // The time in the sim in use, if it says.
    std::optional<label::Utc> simTime_;
    // The other aircraft near the camera, from the sim's last report.
    std::vector<sim::Neighbour> neighbours_;
    // The aircraft near the camera in any direction, likewise.
    std::vector<sim::Nearby> nearby_;
    // Those the window was told of last, and when.
    std::vector<sim::Nearby> uiNearby_;
    std::optional<Clock::time_point> uiNearbyAt_;
    protocol::UiMap map_{.rangeNm = 3, .rangesNm = {1, 3, 5, 10}, .shown = true};
    protocol::UiTheme theme_ = protocol::UiTheme::SYSTEM;
    // The view removed last, for `position undo`, its place in the list, and whether it was marked as the
    // default.
    struct Removed {
        session::Icao icao;
        session::NamedView view;
        std::size_t place = 0;
        bool marked = false;
    };
    std::optional<Removed> removed_;
    // The look and zoom keys' framing, kept across targets until `reset`. The nudge is counted in
    // `kNudgeStep`s.
    int nudgeRightSteps_ = 0;
    int nudgeUpSteps_ = 0;
    // A EuroScope plugin (ADR 0013), kept once it goes quiet so a request it resends isn't repeated.
    struct EuroScope {
        bool alive = false;
        Clock::time_point heardAt{};
        // The flight plan it last sent, for the label.
        std::optional<protocol::EsFlight> flight;
        // The aircraft it last said transmit, or nothing if it has no RDF to hear them from.
        std::optional<std::vector<std::string>> transmitting;
        std::int64_t answeredId = 0;
        std::vector<std::string> lines;
        std::optional<protocol::EsStatus> sent;
        Clock::time_point sentAt{};
    };
    // `es` now hears `next` transmit: those that began and ended since its last list.
    void transmitting(EuroScope& es, const std::optional<std::vector<std::string>>& next,
                      Clock::time_point now);
    std::map<EsPlugin, EuroScope> euroScopes_;
    // What VATSIM's data last said, and of which aircraft.
    std::string vatsimFor_;
    vatsim::Answer vatsim_ = vatsim::Looking{};

    // The plan for `callsign` of the first EuroScope whose plan `has` what is wanted.
    const protocol::EsFlight* euroScopePlan(const std::string& callsign,
                                            bool (*has)(const protocol::EsFlight&)) const;
    // EuroScope's plan for `callsign`, if it has a route.
    const protocol::EsFlight* euroScopeRoute(const std::string& callsign) const;
    // The last given to lines for any EuroScope.
    std::int64_t messageId_;
    // The browser extension (ADR 0014): the callsign it last selected, as it sent it.
    bool browserAlive_ = false;
    // Said once a run: the extension connects each time its menu opens.
    bool browserGreeted_ = false;
    bool browserBroken_ = false;
    Clock::time_point browserHeardAt_{};
    std::optional<std::string> browserSelected_;
    // Why only the followed aircraft has a label though more were asked for.
    std::optional<std::string> labelNote_;
    // The X-Plane plugin reports the other aircraft when asked: false once it is seen not to.
    bool pluginListsOthers_ = true;
    // It draws the labels itself, as its last report says.
    bool pluginDrawsLabels_ = false;
    // The labels it was last sent, and when.
    std::optional<protocol::XplaneLabels> labelsSent_;
    Clock::time_point labelsSentAt_{};
    std::optional<std::string> browserAnswer_;
    Clock::time_point browserAnsweredAt_{};
    Clock::time_point browserCheckedAt_{};
    // The Stream Deck plugins, by `DeckKind` (ADR 0022).
    struct Deck {
        bool alive = false;
        bool greeted = false;
        bool nearby = false;
        Clock::time_point heardAt{};
    };
    std::array<Deck, 2> decks_{};
    bool deckAlive() const;
    // Presses of the look and zoom keys, from a deck or the window; nothing while the camera isn't held.
    void turn(std::int64_t right, std::int64_t up, std::int64_t in, std::vector<std::string>& out);
    // What a deck and the window are told of the camera and the aircraft followed.
    protocol::BrowserCamera cameraState() const;
    std::optional<protocol::DeckFollowing> deckFollowing() const;
    std::optional<double> shownZoom() const;
    // The window (ADR 0021).
    bool windowShown_ = false;
    bool phoneShown_ = false;
    Phones* phones_ = nullptr;
    std::string phoneFailure_;
    std::optional<protocol::UiAnswer> uiAnswer_;
    std::optional<protocol::UiState> uiSent_;
    Clock::time_point uiCheckedAt_{};
    // Whether a Stream Deck shows the aircraft near the camera.
    bool deckNearby() const;
    Clock::time_point deckCheckedAt_{};
    std::optional<protocol::DeckStatus> deckSent_;
    Clock::time_point deckSentAt_{};
    std::optional<protocol::BrowserStatus> browserSent_;
    Clock::time_point browserSentAt_{};
    // The camera follows whoever is transmitting (ADR 0023).
    bool voice_ = false;
    session::Voices voices_;
    // The user chose the aircraft followed since `voice` was turned on.
    bool chosenOverVoice_ = false;
    // Whether TrackAudio is connected, as last told.
    std::optional<bool> trackAudio_;
    // As last told.
    VoiceFrom voiceFrom_ = VoiceFrom::Unknown;
};

}  // namespace spyglass::app
