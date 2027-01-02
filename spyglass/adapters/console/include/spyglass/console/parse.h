#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "spyglass/rig/callsign.h"
#include "spyglass/session/saved_views.h"
#include "spyglass/session/session.h"

/// The console's typed commands (ADR 0007 rule 6, issue #19). Parsing is all this knows: what a
/// command does is the app's.
namespace spyglass::console {

/// A saved view by name (issue #44). Without an ICAO, it is at the airport in context.
struct ViewRef {
    std::optional<session::Icao> icao;
    session::ViewName name;
};

/// Take the sim's camera where it is, or at a saved view.
struct Acquire {
    std::optional<ViewRef> view;
};
/// Give the camera back.
struct Release {};
/// Move the camera. Latitude within ±90, longitude within ±180; all finite.
struct Position {
    /// Degrees north.
    double latDeg;
    /// Degrees east.
    double lonDeg;
    /// Metres above mean sea level; nothing keeps the current altitude.
    std::optional<double> altM;
};
/// Save the camera's view under a name, replacing a view saved under it before.
struct SaveView {
    ViewRef ref;
};
/// Move the camera to a saved view: position, heading, pitch and zoom.
struct LoadView {
    ViewRef ref;
};
/// List an airport's saved views; without an ICAO, the airport in context's.
struct ListViews {
    std::optional<session::Icao> icao;
};
/// Mark a saved view as its airport's default.
struct DefaultView {
    ViewRef ref;
};
/// Give a saved view another name at its airport.
struct RenameView {
    ViewRef ref;
    session::ViewName newName;
};
/// Remove a saved view.
struct DeleteView {
    ViewRef ref;
};

/// Bring back the view removed last.
struct UndeleteView {};
/// Add the saved views in a file someone shared (ADR 0020).
struct ImportViews {
    /// The file's path, in UTF-8.
    std::string path;
};
/// Write saved views to a zip file to share (ADR 0020).
struct ExportViews {
    /// The airport; nothing means the one in context.
    std::optional<session::Icao> icao;
    /// Every airport instead.
    bool all = false;
};
/// Aim at an aircraft.
struct Track {
    /// The aircraft.
    rig::Callsign callsign;
};
/// Stop aiming at an aircraft.
struct ClearTarget {};
/// Set how far away an aircraft can be and still be followed.
struct SetRange {
    session::Range range;
};
/// Open Spyglass's window, or close it (ADR 0021 rule 9).
struct Ui {
    bool on = true;
};
/// Let phones and tablets on the home network open Spyglass's page (ADR 0024).
struct Phone {
    enum class Ask {
        /// Listen, and show a code to pair one with.
        On,
        Off,
        /// Show a new code.
        Code,
        /// Have every device pair again.
        Forget,
    };
    Ask ask;
};
/// How auto-zoom frames the target (issue #33).
enum class AutoZoomMode {
    /// The view's own zoom.
    Off,
    /// Zoom with the target's distance, with its surroundings around it.
    Wide,
    /// Zoom with the target's distance, close up.
    Spotter,
};
/// Set auto-zoom.
struct AutoZoom {
    AutoZoomMode mode;
};
/// Set how the camera goes to a new target: swinging there as an operator would, or cutting to it.
struct Cinematic {
    bool on;
    /// The fastest it swings, in degrees a second, from `rig::kSlowestPanDegPerSecond` to
    /// `rig::kFastestPanDegPerSecond`; nothing keeps the speed set before.
    std::optional<double> panDegPerSecond = std::nullopt;
};
/// Have the camera follow whichever aircraft is transmitting, or not (ADR 0023).
struct Voice {
    bool on;
    /// The shortest time the camera stays with each, from `session::kShortestVoiceStaySeconds` to
    /// `session::kLongestVoiceStaySeconds`; nothing keeps the time set before.
    std::optional<double> staySeconds = std::nullopt;
};
/// Which aircraft have a label (ADR 0015).
enum class LabelMode {
    /// None.
    Off,
    /// The one followed.
    On,
    /// The one followed, and every other near the camera that isn't parked.
    Active,
    /// The one followed, and every other near the camera.
    All,
};
/// Set which aircraft have a label.
struct Label {
    LabelMode mode;
};
/// How the labels look (ADR 0015).
enum class LabelLook {
    /// By the light where the camera is.
    Auto,
    /// Light.
    Day,
    /// Dark.
    Night,
};
/// Set how the labels look.
struct SetLabelLook {
    LabelLook look;
};
/// What the labels say (ADR 0015 rule 14).
enum class LabelStyle {
    /// Airline, route, type, altitude and distance.
    Card,
    /// A controller's: wake category, altitude, type and distance.
    Radar,
};
/// Set what the labels say.
struct SetLabelStyle {
    LabelStyle style;
};
/// Draw the camera and saved views on EuroScope's radar screen, or hide them (ADR 0013 rule 10).
struct Radar {
    bool on;
};
/// The key that, held with a left click in EuroScope, picks the aircraft to follow (ADR 0013 rule 12).
enum class ClickKey { Ctrl, Alt, Shift };
/// The key named `name`, in any case; nothing if it isn't one.
std::optional<ClickKey> clickKeyNamed(std::string_view name);
/// The key's name as shown, such as `Ctrl`.
std::string nameOf(ClickKey key);
/// Set the key that picks aircraft in EuroScope.
struct SetClickKey {
    ClickKey key;
};
/// Undo the look keys' framing: centre the target again (ADR 0012).
struct Reset {};
/// Show the camera, target and link.
struct Status {};
/// List the commands.
struct Help {};
/// Release the camera and exit.
struct Quit {};

/// A command the user typed.
using Command = std::variant<Acquire, Release, Position, SaveView, LoadView, ListViews, DefaultView,
                             RenameView, DeleteView, UndeleteView, ImportViews, ExportViews, Track,
                             ClearTarget, SetRange, Ui, Phone, AutoZoom, Cinematic, Voice, Label,
                             SetLabelLook, SetLabelStyle, Radar, SetClickKey, Reset, Status, Help, Quit>;

/// A line that isn't a command, with the line to show the user.
struct Usage {
    /// What to type instead.
    std::string message;
};

/// A blank line: nothing to do, nothing to say.
struct Empty {};

/// What a typed line was.
using Parsed = std::variant<Command, Usage, Empty>;

/// The command `line` types. Command names ignore case. A file's full path alone imports it: that is what a
/// terminal types when a file is dropped on it.
Parsed parse(std::string_view line);

/// Where the commands are typed.
enum class Front {
    /// Spyglass's own console, which takes every command but `radar`.
    Console,
    /// EuroScope, after `.spyglass`, which takes every command but `quit`, `position import` and
    /// `position export`, and `radar` too (ADR 0013).
    EuroScope,
};

/// One line per command `front` takes, for `help`.
std::string helpText(Front front = Front::Console);

}  // namespace spyglass::console
