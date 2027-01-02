#include "spyglass/console/parse.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <locale>
#include <span>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

#include "spyglass/rig/rig.h"
#include "spyglass/session/voices.h"

namespace spyglass::console {

namespace {

constexpr const char* kPositionUsage = "usage: position <lat> <lon> [alt m MSL]";
constexpr const char* kAcquireUsage = "usage: acquire [ICAO] [view]";
constexpr const char* kImportUsage =
    "usage: position import <zip file>, or drop the file on Spyglass's window and press Enter";
constexpr const char* kNameRule = "a view's name is up to 32 letters, digits, - and _";

std::vector<std::string> words(std::string_view line) {
    std::vector<std::string> out;
    std::string word;
    for (const char c : line) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!word.empty()) out.push_back(std::move(word));
            word.clear();
        } else {
            word += c;
        }
    }
    if (!word.empty()) out.push_back(std::move(word));
    return out;
}

std::string_view trimmed(std::string_view s) {
    constexpr const char* kSpace = " \t\r\n\v\f";
    const auto first = s.find_first_not_of(kSpace);
    if (first == std::string_view::npos) return {};
    return s.substr(first, s.find_last_not_of(kSpace) - first + 1);
}

// What follows the first `count` words.
std::string_view afterWords(std::string_view line, int count) {
    line = trimmed(line);
    for (; count > 0; --count) {
        const auto end = std::find_if(line.begin(), line.end(),
                                      [](char c) { return std::isspace(static_cast<unsigned char>(c)); });
        line = trimmed(line.substr(static_cast<std::size_t>(end - line.begin())));
    }
    return line;
}

// Whether `path` is a full path, on Windows (`C:\...`, `\\server\...`) or elsewhere (`/...`).
bool isFullPath(std::string_view path) {
    if (path.starts_with('/') || path.starts_with("\\\\")) return true;
    return path.size() > 2 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
           (path[2] == '\\' || path[2] == '/');
}

// The path a terminal typed for a dropped file, without its quotes and escapes. Windows puts double quotes
// round a path with spaces; Mac's Terminal has a backslash before each space or sign, and Linux's
// terminals single quotes round it all, with '\'' for one inside.
std::string unquoted(std::string_view typed) {
    typed = trimmed(typed);
    if (typed.size() >= 2 && typed.front() == '"' && typed.back() == '"')
        return std::string(typed.substr(1, typed.size() - 2));
    if (!typed.starts_with('/') && !typed.starts_with("'/")) return std::string(typed);
    std::string path;
    bool quoted = false;
    for (std::size_t i = 0; i < typed.size(); ++i) {
        if (typed[i] == '\'')
            quoted = !quoted;
        else if (typed[i] == '\\' && !quoted && i + 1 < typed.size())
            path += typed[++i];
        else
            path += typed[i];
    }
    return path;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The whole word as a finite number, or nothing.
std::optional<double> number(const std::string& word) {
    // Not std::from_chars, which needs macOS 26 for a double. A stream alone would take hex and a leading +.
    if (word.starts_with('+') || word.find_first_not_of("0123456789+-.eE") != std::string::npos)
        return std::nullopt;
    std::istringstream in(word);
    in.imbue(std::locale::classic());
    double value = 0;
    if (!(in >> value) || in.peek() != std::istringstream::traits_type::eof() || !std::isfinite(value))
        return std::nullopt;
    return value;
}

// The view named by `args` (`<view>` or `<ICAO> <view>`), else the usage error `usage`.
std::variant<ViewRef, Usage> viewRef(std::span<const std::string> args, const std::string& usage) {
    if (args.empty() || args.size() > 2) return Usage{usage};
    std::optional<session::Icao> icao;
    if (args.size() == 2) {
        icao = session::Icao::parse(args[0]);
        if (!icao) return Usage{usage};
    }
    const auto name = session::ViewName::parse(args.back());
    if (!name) return Usage{kNameRule};
    return ViewRef{icao, *name};
}

// `make` given the view `w` names after its first `skip` words, or the usage error.
template <class Make>
Parsed withView(const std::vector<std::string>& w, std::size_t skip, const std::string& usage, Make make) {
    auto ref = viewRef(std::span(w).subspan(skip), usage);
    if (auto* u = std::get_if<Usage>(&ref)) return *u;
    return Command{make(std::get<ViewRef>(std::move(ref)))};
}

Parsed acquire(const std::vector<std::string>& w) {
    if (w.size() == 1) return Command{Acquire{}};
    return withView(w, 1, kAcquireUsage, [](ViewRef r) { return Acquire{std::move(r)}; });
}

Parsed renameView(const std::vector<std::string>& w) {
    constexpr const char* kUsage = "usage: position rename [ICAO] <old> <new>";
    if (w.size() < 4) return Usage{kUsage};
    auto ref = viewRef(std::span(w).subspan(2, w.size() - 3), kUsage);
    if (auto* u = std::get_if<Usage>(&ref)) return *u;
    const auto newName = session::ViewName::parse(w.back());
    if (!newName) return Usage{kNameRule};
    return Command{RenameView{std::get<ViewRef>(std::move(ref)), *newName}};
}

Parsed listViews(const std::vector<std::string>& w) {
    constexpr const char* kUsage = "usage: position list [ICAO]";
    if (w.size() == 2) return Command{ListViews{}};
    if (w.size() > 3) return Usage{kUsage};
    const auto icao = session::Icao::parse(w[2]);
    if (!icao) return Usage{kUsage};
    return Command{ListViews{icao}};
}

Parsed exportViews(const std::vector<std::string>& w) {
    if (w.size() == 2) return Command{ExportViews{}};
    if (w.size() == 3 && lower(w[2]) == "all") return Command{ExportViews{std::nullopt, true}};
    const auto icao = w.size() == 3 ? session::Icao::parse(w[2]) : std::nullopt;
    if (!icao) return Usage{"usage: position export [ICAO], or position export all"};
    return Command{ExportViews{icao}};
}

// `position <action> ...` (issue #44), or nothing if `action` isn't one.
std::optional<Parsed> viewAction(const std::vector<std::string>& w, const std::string& action) {
    const std::string usage = "usage: position " + action + " [ICAO] <view>";
    if (action == "save") return withView(w, 2, usage, [](ViewRef r) { return SaveView{std::move(r)}; });
    if (action == "load") return withView(w, 2, usage, [](ViewRef r) { return LoadView{std::move(r)}; });
    if (action == "default")
        return withView(w, 2, usage, [](ViewRef r) { return DefaultView{std::move(r)}; });
    if (action == "rename") return renameView(w);
    if (action == "delete") return withView(w, 2, usage, [](ViewRef r) { return DeleteView{std::move(r)}; });
    if (action == "undo")
        return w.size() == 2 ? Parsed{Command{UndeleteView{}}} : Usage{"usage: position undo"};
    if (action == "list") return listViews(w);
    if (action == "export") return exportViews(w);
    // The name `load` replaced, as it read too like `save`.
    if (action == "set") return Usage{"position set is now position load [ICAO] <view>"};
    return std::nullopt;
}

Parsed position(const std::vector<std::string>& w) {
    if (w.size() >= 2) {
        if (auto parsed = viewAction(w, lower(w[1]))) return *parsed;
        // A word, not a number, meant a view action.
        if (std::isalpha(static_cast<unsigned char>(w[1][0])))
            return Usage{std::string(kPositionUsage) +
                         ", or position save|load|list|default|rename|delete|undo|import|export"};
    }
    if (w.size() < 3 || w.size() > 4) return Usage{kPositionUsage};
    const auto lat = number(w[1]);
    const auto lon = number(w[2]);
    const auto alt = w.size() == 4 ? number(w[3]) : std::nullopt;
    if (!lat || !lon || (w.size() == 4 && !alt)) return Usage{kPositionUsage};
    if (std::abs(*lat) > 90 || std::abs(*lon) > 180)
        return Usage{"latitude must be within ±90 and longitude within ±180"};
    return Command{Position{*lat, *lon, alt}};
}

Parsed track(const std::vector<std::string>& w) {
    std::string rest;
    for (std::size_t i = 1; i < w.size(); ++i) rest += w[i];
    const auto callsign = rig::Callsign::parse(rest);
    if (!callsign) return Usage{"usage: track <callsign>"};
    return Command{Track{*callsign}};
}

Parsed autoZoom(const std::vector<std::string>& w) {
    const std::string setting = w.size() == 2 ? lower(w[1]) : "";
    if (setting == "off") return Command{AutoZoom{AutoZoomMode::Off}};
    // `on` was the setting's name up to 0.2.1.
    if (setting == "wide" || setting == "on") return Command{AutoZoom{AutoZoomMode::Wide}};
    if (setting == "spotter") return Command{AutoZoom{AutoZoomMode::Spotter}};
    return Usage{"usage: autozoom off|wide|spotter"};
}

std::string whole(double value) { return std::to_string(std::lround(value)); }

Parsed cinematic(const std::vector<std::string>& w) {
    const std::string setting = w.size() == 2 ? lower(w[1]) : "";
    if (setting == "on") return Command{Cinematic{true}};
    if (setting == "off") return Command{Cinematic{false}};
    const auto speed = number(setting);
    if (!speed) return Usage{"usage: cinematic on|off, or cinematic <deg/s>"};
    if (*speed < rig::kSlowestPanDegPerSecond || *speed > rig::kFastestPanDegPerSecond)
        return Usage{"cinematic's speed must be from " + whole(rig::kSlowestPanDegPerSecond) + " to " +
                     whole(rig::kFastestPanDegPerSecond) + " degrees a second"};
    return Command{Cinematic{true, speed}};
}

Parsed voice(const std::vector<std::string>& w) {
    const std::string setting = w.size() == 2 ? lower(w[1]) : "";
    if (setting == "on") return Command{Voice{true}};
    if (setting == "off") return Command{Voice{false}};
    const auto stay = number(setting);
    if (!stay) return Usage{"usage: voice on|off, or voice <seconds>"};
    if (*stay < session::kShortestVoiceStaySeconds || *stay > session::kLongestVoiceStaySeconds)
        return Usage{"voice's time on each aircraft must be from " +
                     whole(session::kShortestVoiceStaySeconds) + " to " +
                     whole(session::kLongestVoiceStaySeconds) + " seconds"};
    return Command{Voice{true, stay}};
}

Parsed range(const std::vector<std::string>& w) {
    const auto nm = w.size() == 2 ? number(w[1]) : std::nullopt;
    if (!nm) return Usage{"usage: range <NM>"};
    const auto range = session::Range::nauticalMiles(*nm);
    if (!range)
        return Usage{"the range must be from " + whole(session::kShortestRangeNm) + " to " +
                     whole(session::kLongestRangeNm) + " NM"};
    return Command{SetRange{*range}};
}

Parsed ui(const std::vector<std::string>& w) {
    const std::string setting = w.size() == 2 ? lower(w[1]) : "";
    if (setting == "on") return Command{Ui{true}};
    if (setting == "off") return Command{Ui{false}};
    return Usage{"usage: ui on|off"};
}

Parsed phone(const std::vector<std::string>& w) {
    const std::string setting = w.size() == 2 ? lower(w[1]) : "";
    if (w.size() == 1) return Command{Phone{Phone::Ask::Code}};
    if (setting == "on") return Command{Phone{Phone::Ask::On}};
    if (setting == "off") return Command{Phone{Phone::Ask::Off}};
    if (setting == "forget") return Command{Phone{Phone::Ask::Forget}};
    return Usage{"usage: phone [on|off|forget]"};
}

Parsed label(const std::vector<std::string>& w) {
    const std::string setting = w.size() == 2 ? lower(w[1]) : "";
    if (setting == "off") return Command{Label{LabelMode::Off}};
    if (setting == "on") return Command{Label{LabelMode::On}};
    if (setting == "active") return Command{Label{LabelMode::Active}};
    if (setting == "all") return Command{Label{LabelMode::All}};
    if (setting == "auto") return Command{SetLabelLook{LabelLook::Auto}};
    if (setting == "day") return Command{SetLabelLook{LabelLook::Day}};
    if (setting == "night") return Command{SetLabelLook{LabelLook::Night}};
    if (setting == "card") return Command{SetLabelStyle{LabelStyle::Card}};
    if (setting == "radar") return Command{SetLabelStyle{LabelStyle::Radar}};
    return Usage{"usage: labels off|on|active|all, labels auto|day|night, or labels card|radar"};
}

Parsed radar(const std::vector<std::string>& w) {
    const std::string setting = w.size() == 2 ? lower(w[1]) : "";
    if (setting == "on") return Command{Radar{true}};
    if (setting == "off") return Command{Radar{false}};
    return Usage{"usage: radar on|off"};
}

Parsed clickKey(const std::vector<std::string>& w) {
    if (const auto key = w.size() == 2 ? clickKeyNamed(w[1]) : std::nullopt)
        return Command{SetClickKey{*key}};
    return Usage{"usage: click ctrl|alt|shift"};
}

}  // namespace

std::optional<ClickKey> clickKeyNamed(std::string_view name) {
    const std::string wanted = lower(std::string(name));
    for (const ClickKey key : {ClickKey::Ctrl, ClickKey::Alt, ClickKey::Shift})
        if (wanted == lower(nameOf(key))) return key;
    return std::nullopt;
}

std::string nameOf(ClickKey key) {
    switch (key) {
        case ClickKey::Ctrl:
            return "Ctrl";
        case ClickKey::Alt:
            return "Alt";
        case ClickKey::Shift:
            return "Shift";
    }
    throw std::invalid_argument("[CON-CLICK-KEY] unknown click key");
}

Parsed parse(std::string_view line) {
    const auto w = words(line);
    if (w.empty()) return Empty{};
    if (auto dropped = unquoted(line); isFullPath(dropped)) return Command{ImportViews{std::move(dropped)}};
    const std::string name = lower(w[0]);
    if (name == "position" || name == "pos") {
        // Not by words: a path may have spaces.
        if (w.size() > 1 && lower(w[1]) == "import") {
            auto path = unquoted(afterWords(line, 2));
            if (path.empty()) return Usage{kImportUsage};
            return Command{ImportViews{std::move(path)}};
        }
        return position(w);
    }
    if (name == "track") return track(w);
    if (name == "range") return range(w);
    if (name == "ui") return ui(w);
    if (name == "phone") return phone(w);
    if (name == "autozoom") return autoZoom(w);
    if (name == "cinematic") return cinematic(w);
    if (name == "voice") return voice(w);
    // `label` is its old name.
    if (name == "labels" || name == "label") return label(w);
    if (name == "radar") return radar(w);
    if (name == "click") return clickKey(w);

    const auto bare = [&](Command command) -> Parsed {
        if (w.size() > 1) return Usage{"usage: " + name};
        return command;
    };
    if (name == "acquire") return acquire(w);
    if (name == "release") return bare(Release{});
    if (name == "none") return bare(ClearTarget{});
    if (name == "reset") return bare(Reset{});
    if (name == "status") return bare(Status{});
    if (name == "help") return bare(Help{});
    if (name == "quit") return bare(Quit{});
    return Usage{"unknown command '" + w[0] + "': type help"};
}

std::string helpText(Front front) {
    std::vector<std::pair<std::string, std::string>> lines{
        {"acquire", "take the sim's camera where it is"},
        {"acquire [ICAO] <view>", "take the camera at a saved view"},
        {"release", "give the camera back"},
        {"position <lat> <lon> [alt]", "move the camera (alt in m MSL; left out, keeps the current one)"},
        {"position save [ICAO] <view>", "save the camera's view under that name"},
        {"position load [ICAO] <view>", "move the camera to a saved view"},
        {"position list [ICAO]", "list an airport's saved views"},
        {"position default [ICAO] <view>", "make a saved view the airport's default"},
        {"position rename [ICAO] <old> <new>", "give a saved view another name"},
        {"position delete [ICAO] <view>", "remove a saved view"},
        {"track <callsign>", "aim at that aircraft"},
        {"none", "stop aiming at an aircraft"},
        {"range <NM>", "stop aiming at an aircraft that flies off beyond this: " +
                           whole(session::kShortestRangeNm) + " to " + whole(session::kLongestRangeNm) +
                           ", " + whole(session::kStandardRangeNm) + " to start with"},
        {"autozoom off|wide|spotter",
         "zoom with the target's distance (wide: far out, spotter: close up), or stop"},
        {"cinematic on|off", "swing the camera to a new aircraft, or jump straight to it"},
        {"cinematic <deg/s>", "swing no faster than this: " + whole(rig::kSlowestPanDegPerSecond) + " to " +
                                  whole(rig::kFastestPanDegPerSecond) + ", " + whole(rig::kPanDegPerSecond) +
                                  " to start with"},
        {"voice on|off", "aim at whichever aircraft is transmitting, from TrackAudio"},
        {"voice <seconds>", "stay at least this long on each: " + whole(session::kShortestVoiceStaySeconds) +
                                " to " + whole(session::kLongestVoiceStaySeconds) + ", " +
                                whole(session::kVoiceStaySeconds) + " to start with"},
        {"labels off|on|active|all",
         "label the aircraft, or also those near the camera (active: not parked)"},
        {"labels auto|day|night", "dark labels at night in the sim, or always light or dark"},
        {"labels card|radar", "label with airline and route, or as a controller's radar label"},
        {"ui on|off", "open Spyglass's window, now and at each start, or close it"},
        {"phone [on|off|forget]", "open Spyglass on a phone or tablet at home, with the code it shows"},
        {"reset", "centre the aircraft again after the look keys"},
        {"status", "show the camera, target and X-Plane link"},
    };
    if (front == Front::Console) {
        lines.emplace_back("position undo", "bring back the view removed last");
        lines.emplace_back("position import <zip>", "add the views in a file someone shared");
        lines.emplace_back("position export [ICAO]", "put an airport's saved views in a zip file to share");
        lines.emplace_back("position export all", "put every saved view in one");
        lines.emplace_back("quit", "release the camera and exit");
    } else {
        lines.emplace_back("radar on|off",
                           "draw the camera and saved views on the radar screen, or hide them");
        lines.emplace_back("click ctrl|alt|shift", "the key to hold when you click an aircraft to follow it");
    }
    std::size_t width = 0;
    for (const auto& [form, _] : lines) width = std::max(width, form.size());
    std::string text;
    for (const auto& [form, what] : lines) {
        if (!text.empty()) text += '\n';
        text += form + std::string(width + 2 - form.size(), ' ') + what;
    }
    text += "\nWithout an ICAO, the airport is the last one named, or the one whose views are nearby.";
    text += "\npos is short for position.";
    if (front == Front::Console)
        text += "\nTo import a zip file of views, you can also drop it on this window and press Enter.";
    return text;
}

}  // namespace spyglass::console
