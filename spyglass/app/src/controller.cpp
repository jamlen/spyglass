#include "spyglass/app/controller.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

#include "spyglass/label/names.h"
#include "spyglass/link/link.h"
#include "spyglass/protocol/schemas.h"

namespace spyglass::app {

namespace {

namespace own = session::ownership;
using sim::Sim;

std::string simName(Sim s) { return s == Sim::XPlane ? "X-Plane" : "MSFS"; }

// What answers for the sim: the plugin in X-Plane, SimConnect in MSFS.
std::string linkName(Sim s) { return s == Sim::XPlane ? "X-Plane plugin" : "MSFS"; }

constexpr double kMetresPerNm = 1852.0;
constexpr double kMetresPerFoot = 0.3048;

template <class... Fs>
struct Overloaded : Fs... {
    using Fs::operator()...;
};

std::string format(const char* fmt, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof buf, fmt, args...);
    return buf;
}

std::string viewText(const session::View& v) {
    return format("%.6f, %.6f, %.1f m, heading %.0f, pitch %.0f, zoom %.1f", v.camera().latDeg,
                  v.camera().lonDeg, v.camera().altM, v.aim().headingDeg, v.aim().pitchDeg, v.zoom());
}

std::optional<session::View> fromWire(const protocol::View& v) {
    return session::View::make({v.latDeg, v.lonDeg, v.altM}, {v.headingDeg, v.pitchDeg}, v.zoom);
}

protocol::View toWire(const session::View& v) {
    return {v.camera().altM,   v.aim().headingDeg, v.camera().latDeg,
            v.camera().lonDeg, v.aim().pitchDeg,   v.zoom()};
}

struct FromWire {
    std::vector<session::AirportViews> airports;
    // How many views can't be used, and aren't in `airports`.
    std::size_t unusable = 0;
};

FromWire fromWire(const protocol::SavedViews& saved) {
    FromWire out;
    for (const auto& wire : saved.airports) {
        const auto icao = session::Icao::parse(wire.icao);
        if (!icao) {
            out.unusable += wire.views.size();
            continue;
        }
        session::AirportViews airport{*icao, {}, std::nullopt};
        if (wire.defaultView) airport.marked = session::ViewName::parse(*wire.defaultView);
        for (const auto& named : wire.views) {
            const auto name = session::ViewName::parse(named.name);
            const auto view = fromWire(named.view);
            if (name && view)
                airport.views.push_back({*name, *view});
            else
                ++out.unusable;
        }
        out.airports.push_back(std::move(airport));
    }
    return out;
}

protocol::AirportViews toWire(const session::AirportViews& a) {
    protocol::AirportViews wire{.defaultView = std::nullopt, .icao = a.icao.value(), .views = {}};
    if (a.marked) wire.defaultView = a.marked->value();
    for (const auto& v : a.views) wire.views.push_back({v.name.value(), toWire(v.view)});
    return wire;
}

// The most airports an import names, one a line.
constexpr std::size_t kImportMaxLines = 10;

// Whether a shared view is somewhere the sims can show: a stranger's file could hold any number.
bool plausible(const session::View& v) {
    constexpr double kLowestM = -1000, kHighestM = 100000, kLeastZoom = 0.01, kMostZoom = 1000;
    return v.camera().altM >= kLowestM && v.camera().altM <= kHighestM && v.zoom() >= kLeastZoom &&
           v.zoom() <= kMostZoom;
}

bool sameView(const std::optional<protocol::View>& a, const std::optional<protocol::View>& b) {
    if (!a || !b) return a.has_value() == b.has_value();
    return a->latDeg == b->latDeg && a->lonDeg == b->lonDeg && a->altM == b->altM &&
           a->headingDeg == b->headingDeg && a->pitchDeg == b->pitchDeg && a->zoom == b->zoom;
}

// Everything but `seq`.
bool sameContent(const protocol::Intent& a, const protocol::Intent& b) {
    return a.hold == b.hold && a.acquireId == b.acquireId && a.autoZoom == b.autoZoom &&
           a.cutToTarget == b.cutToTarget && a.nudge.rightShare == b.nudge.rightShare &&
           a.nudge.upShare == b.nudge.upShare && a.target == b.target && a.others == b.others &&
           a.nearbyNm == b.nearbyNm && a.panDegPerSecond == b.panDegPerSecond && sameView(a.view, b.view);
}

bool sameFlight(const protocol::LabelFlight& a, const protocol::LabelFlight& b) {
    const auto all = [](const protocol::LabelFlight& f) {
        return std::tie(f.aircraftType, f.callsign, f.destination, f.operatorCode, f.origin, f.radioCallsign,
                        f.wake);
    };
    return all(a) == all(b);
}

bool sameContent(const protocol::XplaneLabels& a, const protocol::XplaneLabels& b) {
    return a.style == b.style && a.night == b.night && std::ranges::equal(a.flights, b.flights, sameFlight);
}

std::string modeName(console::AutoZoomMode mode) {
    switch (mode) {
        case console::AutoZoomMode::Off:
            return "off";
        case console::AutoZoomMode::Wide:
            return "wide";
        case console::AutoZoomMode::Spotter:
            return "spotter";
    }
    return "[APP-AUTOZOOM] unknown auto-zoom mode";
}

std::optional<double> shareFor(console::AutoZoomMode mode) {
    switch (mode) {
        case console::AutoZoomMode::Off:
            return std::nullopt;
        case console::AutoZoomMode::Wide:
            return rig::kWideShare;
        case console::AutoZoomMode::Spotter:
            return rig::kSpotterShare;
    }
    return std::nullopt;
}

std::int64_t rose(std::int64_t before, std::int64_t after) { return after > before ? after - before : 0; }

// The presses since `last`; none for a count that fell (ADR 0012 rule 2).
protocol::Keys pressesSince(const protocol::Keys& last, const protocol::Keys& now) {
    return {.lookDown = rose(last.lookDown, now.lookDown),
            .lookLeft = rose(last.lookLeft, now.lookLeft),
            .lookRight = rose(last.lookRight, now.lookRight),
            .lookUp = rose(last.lookUp, now.lookUp),
            .zoomIn = rose(last.zoomIn, now.zoomIn),
            .zoomOut = rose(last.zoomOut, now.zoomOut)};
}

constexpr int kMaxNudgeSteps = static_cast<int>(kMaxNudge / kNudgeStep + 0.5);

int nudgedBy(int steps, std::int64_t presses) {
    return static_cast<int>(std::clamp<std::int64_t>(steps + presses, -kMaxNudgeSteps, kMaxNudgeSteps));
}

// A nudge as a share of the view's width; `kMaxNudgeSteps` keeps it within the schema's ±kMaxNudge.
double nudgeShare(int steps) { return steps * kNudgeStep; }

std::string nudgeText(int steps, const char* unit, const char* positive, const char* negative) {
    return format("%.0f%%%s %s", std::abs(nudgeShare(steps)) * 100, unit, steps > 0 ? positive : negative);
}

std::string autoZoomText(console::AutoZoomMode mode) {
    switch (mode) {
        case console::AutoZoomMode::Off:
            return "auto-zoom off: the zoom is the view's";
        case console::AutoZoomMode::Wide:
            return "auto-zoom wide: the zoom follows the target's distance, with room around it";
        case console::AutoZoomMode::Spotter:
            return "auto-zoom spotter: the zoom follows the target's distance, close up";
    }
    return modeName(mode);
}

// The shortest text that reads back as `value`, as the user would have typed it.
std::string typed(double value) {
    // Not std::to_chars, which needs macOS 13.3 for a double.
    std::string text = nlohmann::json(value).dump();
    if (text.ends_with(".0")) text.resize(text.size() - 2);
    return text;
}

std::string speedText(double degPerSecond) { return "at up to " + typed(degPerSecond) + " degrees a second"; }

std::string stayText(double seconds) {
    return "for at least " + typed(seconds) + (seconds == 1 ? " second" : " seconds") + " each";
}

std::string cinematicText(bool on, double degPerSecond) {
    return on ? "cinematic on: the camera swings to a new aircraft, " + speedText(degPerSecond)
              : "cinematic off: the camera jumps straight to a new aircraft";
}

std::string targetLine(const protocol::TargetReport& t, Sim s) {
    switch (t.state) {
        case protocol::TargetState::TRACKING:
            return format("following %s, %.1f km away, ", t.callsign.c_str(), t.rangeM.value_or(0) / 1000) +
                   (t.aircraftType ? *t.aircraftType + ", " : "") +
                   (t.spanM ? format("%.0f m wingspan", *t.spanM) : "size unknown");
        case protocol::TargetState::NOT_FOUND:
            return "no aircraft " + t.callsign + " in " + simName(s) + ": the camera keeps its aim";
        case protocol::TargetState::BAD_POSITION:
            return t.callsign + " has no usable position in " + simName(s) + ": the camera keeps its aim";
    }
    return "[APP-TARGET] unknown target state for " + t.callsign;
}

// A change in a followed aircraft the user didn't ask about.
std::string targetNotice(const protocol::TargetReport& t, Sim s) {
    if (t.state == protocol::TargetState::NOT_FOUND)
        return t.callsign + " is no longer in " + simName(s) + ": the camera keeps its aim";
    return targetLine(t, s);
}

std::string lossText(own::LossReason reason, Sim s) {
    switch (reason) {
        case own::LossReason::ViewChanged:
            return "you changed view in " + simName(s);
        case own::LossReason::NotAcquired:
            return simName(s) + " released it";
        case own::LossReason::SimDisconnected:
            return linkName(s) + " stopped answering";
        case own::LossReason::AcquiredByOther:
            return "another add-on took it";
        case own::LossReason::UserDisabled:
            return "add-on cameras are disabled in the sim";
        case own::LossReason::Refused:
            return "the sim refused it";
    }
    return "[APP-LOSS] unknown reason";
}

std::string cameraText(const own::State& state, Sim s) {
    return std::visit(Overloaded{
                          [](const own::Idle&) { return std::string("not held"); },
                          [&](const own::Acquiring&) { return "asking " + simName(s); },
                          [](const own::Tracking&) { return std::string("held"); },
                          [](const own::Interrupted&) { return std::string("held, interrupted"); },
                          [&](const own::Lost& l) { return "lost (" + lossText(l.reason, s) + ")"; },
                      },
                      state);
}

own::Event statusEvent(sim::Camera camera) {
    switch (camera) {
        case sim::Camera::NotAcquired:
            return own::StatusReceived{own::CameraAvailability::NotAcquired};
        case sim::Camera::Acquired:
            return own::StatusReceived{own::CameraAvailability::Acquired};
        case sim::Camera::AcquiredByOther:
            return own::StatusReceived{own::CameraAvailability::AcquiredByOther};
        case sim::Camera::UserDisabled:
            return own::StatusReceived{own::CameraAvailability::UserDisabled};
        case sim::Camera::ViewChanged:
            return own::ViewChanged{};
    }
    throw std::invalid_argument("[APP-CAMERA] unknown sim camera state");
}

console::AutoZoomMode modeFor(protocol::EsAutoZoom setting) {
    switch (setting) {
        case protocol::EsAutoZoom::OFF:
            return console::AutoZoomMode::Off;
        case protocol::EsAutoZoom::ON:
            return console::AutoZoomMode::Wide;
        case protocol::EsAutoZoom::SPOTTER:
            return console::AutoZoomMode::Spotter;
    }
    throw std::invalid_argument("[APP-ES-AUTOZOOM-KIND] unknown auto-zoom setting");
}

// What EuroScope's label setting is as a console command.
std::variant<console::LabelMode, console::LabelLook, console::LabelStyle> settingOf(
    protocol::EsLabel setting) {
    switch (setting) {
        case protocol::EsLabel::OFF:
            return console::LabelMode::Off;
        case protocol::EsLabel::ON:
            return console::LabelMode::On;
        case protocol::EsLabel::ACTIVE:
            return console::LabelMode::Active;
        case protocol::EsLabel::ALL:
            return console::LabelMode::All;
        case protocol::EsLabel::AUTO:
            return console::LabelLook::Auto;
        case protocol::EsLabel::DAY:
            return console::LabelLook::Day;
        case protocol::EsLabel::NIGHT:
            return console::LabelLook::Night;
        case protocol::EsLabel::CARD:
            return console::LabelStyle::Card;
        case protocol::EsLabel::RADAR:
            return console::LabelStyle::Radar;
    }
    throw std::invalid_argument("[APP-ES-LABEL-KIND] unknown label setting");
}

protocol::EsAutoZoom toBrowser(console::AutoZoomMode mode) {
    switch (mode) {
        case console::AutoZoomMode::Off:
            return protocol::EsAutoZoom::OFF;
        case console::AutoZoomMode::Wide:
            return protocol::EsAutoZoom::ON;
        case console::AutoZoomMode::Spotter:
            return protocol::EsAutoZoom::SPOTTER;
    }
    throw std::invalid_argument("[APP-AUTOZOOM] unknown auto-zoom mode");
}

console::LabelMode modeFor(protocol::BrowserLabel setting) {
    switch (setting) {
        case protocol::BrowserLabel::OFF:
            return console::LabelMode::Off;
        case protocol::BrowserLabel::ON:
            return console::LabelMode::On;
        case protocol::BrowserLabel::ACTIVE:
            return console::LabelMode::Active;
        case protocol::BrowserLabel::ALL:
            return console::LabelMode::All;
    }
    throw std::invalid_argument("[APP-BROWSER-LABEL] unknown label setting");
}

// Which other aircraft the X-Plane plugin is to report for the labels.
std::optional<protocol::Others> othersWanted(console::LabelMode mode) {
    switch (mode) {
        case console::LabelMode::Off:
        case console::LabelMode::On:
            return std::nullopt;
        case console::LabelMode::Active:
            return protocol::Others::ACTIVE;
        case console::LabelMode::All:
            return protocol::Others::ALL;
    }
    throw std::invalid_argument("[APP-LABEL] unknown label mode");
}

protocol::BrowserLabel toBrowser(console::LabelMode mode) {
    switch (mode) {
        case console::LabelMode::Off:
            return protocol::BrowserLabel::OFF;
        case console::LabelMode::On:
            return protocol::BrowserLabel::ON;
        case console::LabelMode::Active:
            return protocol::BrowserLabel::ACTIVE;
        case console::LabelMode::All:
            return protocol::BrowserLabel::ALL;
    }
    throw std::invalid_argument("[APP-LABEL] unknown label mode");
}

std::optional<sim::Phase> fromWire(std::optional<protocol::AircraftPhase> phase) {
    if (!phase) return std::nullopt;
    switch (*phase) {
        case protocol::AircraftPhase::STAND:
            return sim::Phase::Stand;
        case protocol::AircraftPhase::TAXI:
            return sim::Phase::Taxi;
        case protocol::AircraftPhase::DEPARTING:
            return sim::Phase::Departing;
        case protocol::AircraftPhase::APPROACH:
            return sim::Phase::Approach;
        case protocol::AircraftPhase::FLYING:
            return sim::Phase::Flying;
    }
    return std::nullopt;
}

protocol::DeckLabelLook toDeck(console::LabelLook look) {
    switch (look) {
        case console::LabelLook::Auto:
            return protocol::DeckLabelLook::AUTO;
        case console::LabelLook::Day:
            return protocol::DeckLabelLook::DAY;
        case console::LabelLook::Night:
            return protocol::DeckLabelLook::NIGHT;
    }
    throw std::invalid_argument("[APP-LABEL-LOOK] unknown label look");
}

// To the 0.1 NM a deck's key or the window shows, so that neither is drawn again for less.
// As the window shows a height: in feet, to 100.
std::optional<std::int64_t> shownFeet(std::optional<double> metres) {
    if (!metres || !std::isfinite(*metres)) return std::nullopt;
    return std::llround(*metres / kMetresPerFoot / 100) * 100;
}

double shownNm(double metres) { return std::round(metres / kMetresPerNm * 10) / 10; }

// A true heading to 5 degrees, from 0 to 355: a small icon shows no less.
double wholeHeading(double deg) {
    const double turned = std::fmod(std::round(deg / 5) * 5, 360);
    return turned < 0 ? turned + 360 : turned;
}

std::string modeName(console::LabelLook look) {
    switch (look) {
        case console::LabelLook::Auto:
            return "auto";
        case console::LabelLook::Day:
            return "day";
        case console::LabelLook::Night:
            return "night";
    }
    throw std::invalid_argument("[APP-LABEL-LOOK] unknown label look");
}

std::string themeName(protocol::UiTheme theme) {
    switch (theme) {
        case protocol::UiTheme::LIGHT:
            return "light";
        case protocol::UiTheme::DARK:
            return "dark";
        case protocol::UiTheme::SYSTEM:
            break;
    }
    return "system";
}

std::string modeName(console::LabelStyle style) {
    switch (style) {
        case console::LabelStyle::Card:
            return "card";
        case console::LabelStyle::Radar:
            return "radar";
    }
    throw std::invalid_argument("[APP-LABEL-STYLE] unknown label style");
}

std::string modeName(console::LabelMode mode) {
    switch (mode) {
        case console::LabelMode::Off:
            return "off";
        case console::LabelMode::On:
            return "on";
        case console::LabelMode::Active:
            return "active";
        case console::LabelMode::All:
            return "all";
    }
    throw std::invalid_argument("[APP-LABEL] unknown label mode");
}

// How much of the view's width an aircraft `rangeM` away fills at `zoom`.
double spanShare(std::optional<double> spanM, double rangeM, double zoom) {
    return spanM.value_or(rig::kDefaultSpanM) * zoom / (rig::kViewWidthPerRange * rangeM);
}

label::Spot spotOf(const protocol::TargetReport& t) {
    return {.rightShare = t.rightShare.value_or(0),
            .upShare = t.upShare.value_or(0),
            .spanShare = spanShare(t.spanM, t.rangeM.value_or(0), t.zoom.value_or(1))};
}

label::Spot spotOf(const sim::Neighbour& n) {
    return {.rightShare = n.seenAt.rightShare,
            .upShare = n.seenAt.upShare,
            .spanShare = spanShare(n.airframe.spanM, n.rangeM, n.zoom)};
}

// What is known of `n`'s flight; it refers to `n` and `plan`, which may be null.
label::Flight flightOf(const sim::Neighbour& n, const vatsim::Plan* plan) {
    label::Flight flight{.callsign = n.callsign, .origin = {}, .destination = {}, .aircraftType = {}};
    if (n.airframe.type) flight.aircraftType = *n.airframe.type;
    if (plan) {
        flight.origin = plan->origin;
        flight.destination = plan->destination;
        flight.wake = plan->wake;
        if (!plan->aircraftType.empty()) flight.aircraftType = plan->aircraftType;
    }
    return flight;
}

// `flight` for X-Plane's plugin. A plan is what a pilot typed: anything longer than its kind can be, as the
// schema has it, is left out.
protocol::LabelFlight toWire(const label::Flight& flight) {
    const auto upTo = [](std::size_t most, std::string_view text) {
        return std::string(text.size() <= most ? text : std::string_view{});
    };
    return {.aircraftType = upTo(8, flight.aircraftType),
            .callsign = std::string(flight.callsign),
            .destination = upTo(8, flight.destination),
            .operatorCode = upTo(8, flight.operatorCode),
            .origin = upTo(8, flight.origin),
            .radioCallsign = upTo(64, flight.radioCallsign),
            .wake = upTo(1, flight.wake)};
}

std::string positionText(const protocol::EsCommand& r) {
    std::string text = "position";
    for (const auto& value : {r.latDeg, r.lonDeg, r.altM})
        if (value) text += " " + typed(*value);
    return text;
}

// A request's ICAO and view, as typed after the command.
std::string viewArgs(const protocol::EsCommand& r) {
    std::string text;
    for (const auto& word : {r.icao, r.view, r.newName})
        if (word) text += " " + *word;
    return text;
}

// The view a request names, or why it names none.
std::variant<console::ViewRef, std::string> viewRefFrom(const protocol::EsCommand& r) {
    std::optional<session::Icao> icao;
    if (r.icao) {
        icao = session::Icao::parse(*r.icao);
        if (!icao)
            return "[APP-ES-ICAO] EuroScope named the airport \"" + *r.icao + "\", which isn't an ICAO";
    }
    const auto name = r.view ? session::ViewName::parse(*r.view) : std::nullopt;
    if (!name) return "[APP-ES-VIEW] EuroScope asked for a saved view without a usable name";
    return console::ViewRef{icao, *name};
}

// The request as it would be typed in the console.
std::string requestText(const protocol::EsCommand& r) {
    switch (r.kind) {
        case protocol::EsRequestKind::ACQUIRE:
            return "acquire" + viewArgs(r);
        case protocol::EsRequestKind::RELEASE:
            return "release";
        case protocol::EsRequestKind::NONE:
            return "none";
        case protocol::EsRequestKind::TRACK:
            return "track " + r.callsign.value_or("");
        case protocol::EsRequestKind::AUTOZOOM:
            return r.autoZoom ? "autozoom " + modeName(modeFor(*r.autoZoom)) : "autozoom";
        case protocol::EsRequestKind::CINEMATIC:
            if (r.panDegPerSecond) return "cinematic " + typed(*r.panDegPerSecond);
            return r.cinematic ? std::string("cinematic ") + (*r.cinematic ? "on" : "off") : "cinematic";
        case protocol::EsRequestKind::UI:
            return r.ui ? std::string("ui ") + (*r.ui ? "on" : "off") : "ui";
        case protocol::EsRequestKind::VOICE:
            if (r.voiceStaySeconds) return "voice " + typed(*r.voiceStaySeconds);
            return r.voice ? std::string("voice ") + (*r.voice ? "on" : "off") : "voice";
        case protocol::EsRequestKind::RANGE:
            return r.rangeNm ? "range " + typed(*r.rangeNm) : "range";
        case protocol::EsRequestKind::LABEL:
            return r.label ? "labels " + std::visit([](auto s) { return modeName(s); }, settingOf(*r.label))
                           : "labels";
        case protocol::EsRequestKind::POSITION:
            return positionText(r);
        case protocol::EsRequestKind::POSITION_SAVE:
            return "position save" + viewArgs(r);
        case protocol::EsRequestKind::POSITION_LOAD:
            return "position load" + viewArgs(r);
        case protocol::EsRequestKind::POSITION_LIST:
            return "position list" + viewArgs(r);
        case protocol::EsRequestKind::POSITION_DEFAULT:
            return "position default" + viewArgs(r);
        case protocol::EsRequestKind::POSITION_RENAME:
            return "position rename" + viewArgs(r);
        case protocol::EsRequestKind::POSITION_DELETE:
            return "position delete" + viewArgs(r);
        case protocol::EsRequestKind::RESET:
            return "reset";
        case protocol::EsRequestKind::STATUS:
            return "status";
    }
    return "[APP-ES-KIND] unknown request";
}

std::string noAirport(const char* command, const session::ViewName& name) {
    return std::string("no airport in context: type ") + command + " <ICAO> " + name.value();
}

std::string noView(const session::Icao& icao, const session::ViewName& name) {
    return "no view " + name.value() + " at " + icao.value() + ": position list " + icao.value() +
           " shows them";
}

bool sameCamera(const std::optional<protocol::EsCamera>& a, const std::optional<protocol::EsCamera>& b) {
    if (!a || !b) return a.has_value() == b.has_value();
    return a->latDeg == b->latDeg && a->lonDeg == b->lonDeg && a->headingDeg == b->headingDeg;
}

double groundDistanceM(rig::GeoPoint a, rig::GeoPoint b) {
    const rig::Enu offset = rig::toEnu(a, b);
    return std::hypot(offset.eastM, offset.northM);
}

bool sameViews(const std::optional<std::vector<protocol::EsSavedView>>& a,
               const std::optional<std::vector<protocol::EsSavedView>>& b) {
    if (!a || !b) return a.has_value() == b.has_value();
    return std::equal(a->begin(), a->end(), b->begin(), b->end(), [](const auto& x, const auto& y) {
        return x.active == y.active && x.icao == y.icao && x.name == y.name && x.latDeg == y.latDeg &&
               x.lonDeg == y.lonDeg && x.headingDeg == y.headingDeg;
    });
}

// Two views named to or by the browser.
bool sameName(const protocol::BrowserView& a, const protocol::BrowserView& b) {
    return a.icao == b.icao && a.name == b.name;
}

bool samePlace(const protocol::BrowserSavedView& a, const protocol::BrowserSavedView& b) {
    return a.icao == b.icao && a.name == b.name && a.latDeg == b.latDeg && a.lonDeg == b.lonDeg &&
           a.headingDeg == b.headingDeg;
}

bool sameCamera(const std::optional<protocol::BrowserCameraAt>& a,
                const std::optional<protocol::BrowserCameraAt>& b) {
    if (!a || !b) return a.has_value() == b.has_value();
    return a->latDeg == b->latDeg && a->lonDeg == b->lonDeg && a->headingDeg == b->headingDeg &&
           a->following == b->following;
}

// Everything but `seq`.
bool sameStatus(const protocol::BrowserStatus& a, const protocol::BrowserStatus& b) {
    const bool sameAt = a.at && b.at ? sameName(*a.at, *b.at) : a.at.has_value() == b.at.has_value();
    return sameAt && a.airport == b.airport && a.answer == b.answer && a.autoZoom == b.autoZoom &&
           a.camera == b.camera && a.label == b.label && a.labelNote == b.labelNote && a.reason == b.reason &&
           a.tracking == b.tracking &&
           std::equal(a.views.begin(), a.views.end(), b.views.begin(), b.views.end(), samePlace) &&
           sameCamera(a.cameraAt, b.cameraAt);
}

bool held(const own::State& s) {
    return std::holds_alternative<own::Tracking>(s) || std::holds_alternative<own::Interrupted>(s);
}

}  // namespace

Controller::Controller(session::Range range, std::int64_t lastAcquireId, Sim idleSim)
    : range_(range),
      session_(range),
      acquireId_(lastAcquireId),
      idleSim_(idleSim),
      messageId_(lastAcquireId) {
    intent_ = {.acquireId = acquireId_,
               .autoZoom = std::nullopt,
               .cutToTarget = false,
               .hold = false,
               .nearbyNm = std::nullopt,
               .nudge = {},
               .others = std::nullopt,
               .panDegPerSecond = rig::kPanDegPerSecond,
               .seq = 0,
               .target = std::nullopt,
               .type = protocol::IntentType::INTENT,
               .v = protocol::schema::kLinkVersion,
               .view = std::nullopt};
}

std::vector<std::string> Controller::command(const console::Command& command, Clock::time_point now) {
    return std::visit(
        Overloaded{
            [&](const console::Acquire& a) { return acquire(a.view, now); },
            [&](const console::SaveView& v) { return saveView(v.ref); },
            [&](const console::LoadView& v) { return loadView(v.ref, now); },
            [&](const console::ListViews& v) { return listViews(v.icao); },
            [&](const console::DefaultView& v) { return defaultView(v.ref); },
            [&](const console::RenameView& v) { return renameView(v); },
            [&](const console::DeleteView& v) { return deleteView(v.ref); },
            [&](const console::UndeleteView&) { return undeleteView(); },
            [&](const console::ImportViews&) {
                return std::vector<std::string>{"[APP-SHARE] position import needs carryOut"};
            },
            [&](const console::ExportViews&) {
                return std::vector<std::string>{"[APP-SHARE] position export needs carryOut"};
            },
            [&](const console::Release&) { return release(now); },
            [&](const console::Position& p) { return position(p, now); },
            [&](const console::Track& t) { return track(t.callsign, session::Source::Console, now); },
            [&](const console::ClearTarget&) { return clearTarget(session::Source::Console, now); },
            [&](const console::AutoZoom& z) { return autoZoom(z.mode, now); },
            [&](const console::SetRange& r) { return setRange(r.range); },
            [&](const console::Ui& u) { return ui(u.on); },
            [&](const console::Phone& p) { return phone(p.ask, now); },
            [&](const console::Cinematic& c) { return cinematic(c, now); },
            [&](const console::Voice& v) { return setVoice(v); },
            [&](const console::Label& l) { return showLabel(l.mode); },
            [&](const console::SetLabelLook& l) { return setLook(l.look); },
            [&](const console::SetLabelStyle& l) { return setStyle(l.style); },
            [&](const console::Reset&) { return reset(); },
            [&](const console::Status&) { return status(now); },
            [&](const console::Radar&) {
                return std::vector<std::string>{"radar only works in EuroScope: type .spyglass radar on|off"};
            },
            [&](const console::SetClickKey&) {
                return std::vector<std::string>{
                    "click only works in EuroScope: type .spyglass click ctrl|alt|shift"};
            },
            [&](const console::Help&) { return std::vector<std::string>{console::helpText()}; },
            [&](const console::Quit&) {
                quitting_ = true;
                if (!holding()) return std::vector<std::string>{"exiting"};
                std::vector<std::string> ignored;
                apply(own::ReleaseRequested{}, ignored);
                return std::vector<std::string>{"releasing the camera and exiting"};
            },
        },
        command);
}

std::vector<std::string> Controller::acquire(const std::optional<console::ViewRef>& view,
                                             Clock::time_point now) {
    if (view) {
        const auto found = lookUp(*view, "acquire");
        if (const auto* missing = std::get_if<std::string>(&found)) return {*missing};
        const auto& [icao, saved] = std::get<Found>(found);
        lastAirport_ = icao;
        session_.moveTo(saved);
        refresh();
    }
    const auto t = own::next(ownership_, own::AcquireRequested{});
    if (!t.action) {
        if (view && held(ownership_)) {
            await(Awaiting::Move, now);
            return {};
        }
        if (held(ownership_)) return {"camera already held"};
        return {"already asking " + simName(active_) + " for the camera"};
    }
    ownership_ = t.state;
    ++acquireId_;
    refresh();
    if (!alive()) return {linkName(active_) + " not connected yet: the camera will be taken when it answers"};
    await(Awaiting::Acquire, now);
    return {};
}

std::vector<std::string> Controller::release(Clock::time_point now) {
    const bool wasHolding = holding();
    const auto t = own::next(ownership_, own::ReleaseRequested{});
    if (t == own::Transition{ownership_, std::nullopt}) return {"camera not held"};
    ownership_ = t.state;
    // ADR 0011 rule 4: the next acquire starts from wherever the user leaves the sim's view.
    session_.forgetView();
    refresh();
    if (!wasHolding || !alive()) return {"camera released"};
    await(Awaiting::Release, now);
    return {};
}

std::vector<std::string> Controller::position(const console::Position& p, Clock::time_point now) {
    // The rest of the view comes from the current one, else the sim's, else north, level and unzoomed.
    std::optional<session::View> base = session_.view();
    if (!base && simView_) base = fromWire(*simView_);
    const auto alt = p.altM ? p.altM : base ? std::optional(base->camera().altM) : std::nullopt;
    if (!alt) return {"give an altitude: there is no current one yet"};
    const rig::Aim aim = base ? base->aim() : rig::Aim{0, 0};
    const auto view = session::View::make({p.latDeg, p.lonDeg, *alt}, aim, base ? base->zoom() : 1.0);
    if (!view) return {"[APP-POSITION] can't put the camera there"};
    return moveTo(*view, now);
}

std::vector<std::string> Controller::moveTo(const session::View& view, Clock::time_point now) {
    session_.moveTo(view);
    refresh();
    if (!held(ownership_)) return {"the camera will be at " + viewText(view) + " when held"};
    await(Awaiting::Move, now);
    return {};
}

std::optional<session::Icao> Controller::airport(const std::optional<session::Icao>& typed) const {
    if (typed) return typed;
    if (lastAirport_) return lastAirport_;
    if (const auto at = cameraPoint()) return views_.nearby(*at);
    return std::nullopt;
}

std::optional<session::Icao> Controller::airportAtCamera() const {
    const auto at = cameraPoint();
    if (!at || (lastAirport_ && views_.isNear(*lastAirport_, *at))) return lastAirport_;
    if (const auto near = views_.nearby(*at)) return near;
    // One named that has no views yet can't be told from its views' places.
    return lastAirport_ && !views_.at(*lastAirport_) ? lastAirport_ : std::nullopt;
}

std::optional<rig::GeoPoint> Controller::cameraPoint() const {
    if (session_.view()) return session_.view()->camera();
    if (simView_) return rig::GeoPoint{simView_->latDeg, simView_->lonDeg, simView_->altM};
    return std::nullopt;
}

std::string Controller::airportText() const {
    if (lastAirport_) return lastAirport_->value() + ", the last named";
    if (const auto near = airport(std::nullopt)) return near->value() + ", whose views are nearby";
    return "none: name one, as position list EGCC";
}

std::variant<Controller::Found, std::string> Controller::lookUp(const console::ViewRef& ref,
                                                                const char* command) const {
    const auto icao = airport(ref.icao);
    if (!icao) return noAirport(command, ref.name);
    const auto view = views_.find(*icao, ref.name);
    if (!view) return noView(*icao, ref.name);
    return Found{*icao, *view};
}

std::vector<std::string> Controller::saveView(const console::ViewRef& ref) {
    const auto icao = airport(ref.icao);
    if (!icao) return {noAirport("position save", ref.name)};
    std::optional<session::View> shown;
    if (simView_ && alive()) shown = fromWire(*simView_);
    if (!shown) shown = session_.view();
    if (!shown)
        return {"no camera view to save yet: " + simName(active_) + " hasn't said where its camera is"};
    const std::string name = icao->value() + " " + ref.name.value();
    switch (views_.save(*icao, ref.name, *shown)) {
        case session::SaveResult::Full:
            return {format("[APP-VIEWS-FULL] can't save %s: at most %zu airports, and %zu views at each",
                           name.c_str(), session::kMaxAirports, session::kMaxViewsPerAirport)};
        case session::SaveResult::Replaced:
            viewsChanged_ = true;
            lastAirport_ = icao;
            return {"saved over " + name + ": " + viewText(*shown)};
        case session::SaveResult::Added:
            viewsChanged_ = true;
            lastAirport_ = icao;
            return {"saved " + name + ": " + viewText(*shown)};
    }
    return {"[APP-VIEWS-SAVE] unknown save result"};
}

std::vector<std::string> Controller::loadView(const console::ViewRef& ref, Clock::time_point now) {
    const auto found = lookUp(ref, "position load");
    if (const auto* missing = std::get_if<std::string>(&found)) return {*missing};
    const auto& [icao, view] = std::get<Found>(found);
    lastAirport_ = icao;
    return moveTo(view, now);
}

std::vector<std::string> Controller::listViews(const std::optional<session::Icao>& typed) const {
    const auto icao = airport(typed);
    if (!icao) return {"no airport in context: type position list <ICAO>"};
    const session::AirportViews* at = views_.at(*icao);
    if (!at) return {"no views saved at " + icao->value()};
    const auto byDefault = views_.defaultView(*icao);
    std::string names;
    for (const auto& v : at->views) {
        if (!names.empty()) names += ", ";
        names += v.name.value();
        if (v.name == byDefault) names += " (default)";
    }
    return {icao->value() + ": " + names};
}

std::vector<std::string> Controller::defaultView(const console::ViewRef& ref) {
    const auto icao = airport(ref.icao);
    if (!icao) return {noAirport("position default", ref.name)};
    const std::string name = icao->value() + " " + ref.name.value();
    if (!views_.markDefault(*icao, ref.name)) return {noView(*icao, ref.name)};
    viewsChanged_ = true;
    return {name + " is the default view"};
}

std::vector<std::string> Controller::renameView(const console::RenameView& v) {
    const auto icao = airport(v.ref.icao);
    if (!icao) return {noAirport("position rename", v.ref.name) + " " + v.newName.value()};
    switch (views_.rename(*icao, v.ref.name, v.newName)) {
        case session::RenameResult::Missing:
            return {noView(*icao, v.ref.name)};
        case session::RenameResult::Taken:
            return {"there is already a view " + v.newName.value() + " at " + icao->value()};
        case session::RenameResult::Renamed:
            viewsChanged_ = true;
            return {"renamed " + icao->value() + " " + v.ref.name.value() + " to " + v.newName.value()};
    }
    return {"[APP-VIEWS-RENAME] unknown rename result"};
}

std::vector<std::string> Controller::deleteView(const console::ViewRef& ref) {
    const auto icao = airport(ref.icao);
    if (!icao) return {noAirport("position delete", ref.name)};
    const session::AirportViews* at = views_.at(*icao);
    if (!at || !views_.find(*icao, ref.name)) return {noView(*icao, ref.name)};
    const auto it = std::ranges::find(at->views, ref.name, &session::NamedView::name);
    removed_ = Removed{*icao, *it, static_cast<std::size_t>(it - at->views.begin()), at->marked == ref.name};
    views_.remove(*icao, ref.name);
    viewsChanged_ = true;
    return {"removed " + icao->value() + " " + ref.name.value()};
}

std::vector<std::string> Controller::undeleteView() {
    if (!removed_) return {"no view has been removed since Spyglass started"};
    const auto& [icao, was, place, marked] = *removed_;
    const std::string name = icao.value() + " " + was.name.value();
    if (views_.find(icao, was.name))
        return {"there is another " + name + " now: rename or delete that first"};
    if (views_.saveAt(place, icao, was.name, was.view) == session::SaveResult::Full)
        return {"no room to bring back " + name + ": delete another view first"};
    if (marked) views_.markDefault(icao, was.name);
    viewsChanged_ = true;
    removed_.reset();
    return {"brought back " + name};
}

std::vector<std::string> Controller::track(const rig::Callsign& callsign, session::Source source,
                                           Clock::time_point now) {
    std::vector<std::string> out;
    if (voice_) {
        chosenOverVoice_ = true;
        out.push_back("voice waits until you stop following " + callsign.value());
    }
    if (session_.followed() == callsign) {
        // Now the user's choice, no longer the voice's.
        if (session_.selection()->source == session::Source::Voice) session_.choose(source, callsign);
        out.insert(out.begin(), "already following " + callsign.value());
        return out;
    }
    session_.choose(source, callsign);
    lastTarget_.reset();
    refresh();
    if (held(ownership_))
        await(Awaiting::Track, now);
    else
        out.insert(out.begin(), "will follow " + callsign.value() + " once the camera is held");
    return out;
}

std::vector<std::string> Controller::clearTarget(session::Source source, Clock::time_point now) {
    session_.chooseNone(source);
    // Or an aircraft still transmitting would take the camera straight back.
    voices_.forget();
    lastTarget_.reset();
    refresh();
    if (!held(ownership_)) return {"no target: the camera rests at its view"};
    await(Awaiting::Clear, now);
    return {};
}

std::vector<std::string> Controller::autoZoom(console::AutoZoomMode mode, Clock::time_point now) {
    if (autoZoom_ == mode) return {"auto-zoom already " + modeName(mode)};
    autoZoom_ = mode;
    refresh();
    if (!held(ownership_)) return {autoZoomText(mode)};
    await(Awaiting::AutoZoom, now);
    return {};
}

std::vector<std::string> Controller::ui(bool on) {
    if (on ? uiWanted() : !uiOn_) return {"ui already " + uiSetting()};
    uiOn_ = on;
    uiFailed_ = false;
    if (!on) return {"ui off: no window, now or when Spyglass starts"};
    return {
        "ui on: Spyglass's window opens, now and each time Spyglass starts. Closing it stops Spyglass; "
        "ui off closes only the window"};
}

std::vector<std::string> Controller::uiFailed(const std::string& why) {
    uiFailed_ = true;
    return {"no window: " + why + ". Spyglass carries on in the terminal"};
}

std::vector<std::string> Controller::phone(console::Phone::Ask ask, Clock::time_point now) {
    using Ask = console::Phone::Ask;
    if (!phones_) return {"[APP-PHONE] nothing serves phones"};
    const bool on = phones_->status(now).on;
    if (ask == Ask::Off) {
        if (!on) return {"phone already off"};
        phones_->turn(false);
        return {"phone off: no phone or tablet can connect"};
    }
    if (ask == Ask::Forget) {
        phones_->forget();
        return {"every phone and tablet has to be paired again: type phone for a code"};
    }
    if (ask == Ask::Code && !on) return {"phone off: type phone on to use a phone or tablet"};
    if (!on) phones_->turn(true);
    phones_->newCode(now);
    const PhoneStatus status = phones_->status(now);
    if (!status.address) return {"phone on, but this PC is on no home network: connect it to yours first"};
    std::vector<std::string> out{"on your phone or tablet, open " + *status.address + " and type " +
                                 status.code.value_or("")};
    out.push_back(
        "the code is for one device, and works for ten minutes. The device has to be on this PC's network");
#ifdef _WIN32
    out.push_back(
        "if the page doesn't open, let Spyglass use private networks in Windows Security, "
        "Firewall, Allow an app through firewall");
#endif
    return out;
}

std::optional<protocol::UiPhone> Controller::phoneNow(Clock::time_point now) {
    if (!phones_) return std::nullopt;
    PhoneStatus s = phones_->status(now);
    return protocol::UiPhone{.address = std::move(s.address),
                             .code = std::move(s.code),
                             .connected = s.connected,
                             .failure = std::move(s.failure),
                             .on = s.on,
                             .paired = s.paired};
}

std::vector<std::string> Controller::phoneFailed(Clock::time_point now) {
    if (!phones_) return {};
    const std::string failure = phones_->status(now).failure.value_or("");
    if (failure == phoneFailure_) return {};
    phoneFailure_ = failure;
    if (failure.empty()) return {};
    return {"[PHONE-LISTEN] no phone can connect: " + failure + ". Everything else works"};
}

std::vector<std::string> Controller::setRange(session::Range range) {
    if (range_.nm() == range.nm()) return {"range already " + rangeText()};
    range_ = range;
    viewsChanged_ = true;
    const bool resumed = session_.setRange(range);
    refresh();
    std::vector<std::string> out{"range " + rangeText() +
                                 ": an aircraft beyond it is followed until it moves away"};
    if (resumed) out.push_back("following " + session_.followed()->value() + " again");
    return out;
}

std::vector<std::string> Controller::cinematic(const console::Cinematic& wanted, Clock::time_point now) {
    const double speed = wanted.panDegPerSecond.value_or(panDegPerSecond_);
    if (cinematic_ == wanted.on && panDegPerSecond_ == speed)
        return {"cinematic already " + (cinematic_ ? "on, " + speedText(speed) : "off")};
    cinematic_ = wanted.on;
    panDegPerSecond_ = speed;
    viewsChanged_ = true;
    refresh();
    if (!held(ownership_)) return {cinematicText(cinematic_, panDegPerSecond_)};
    await(Awaiting::Cinematic, now);
    return {};
}

std::vector<std::string> Controller::setVoice(const console::Voice& wanted) {
    const bool on = wanted.on;
    const bool resumes = on && voiceWaitsFor();
    const double stay = wanted.staySeconds.value_or(voices_.staySeconds());
    const bool newStay = stay != voices_.staySeconds();
    if (voice_ == on && !resumes && !newStay)
        return {on ? "voice already on, " + stayText(stay) : "voice already off"};
    if (newStay) {
        voices_.setStay(stay);
        viewsChanged_ = true;
    }
    if (voice_ != on) {
        voices_.forget();
        trackAudio_.reset();
        voiceFrom_ = VoiceFrom::Unknown;
    }
    voice_ = on;
    chosenOverVoice_ = false;
    refresh();
    if (on)
        return {held(ownership_)
                    ? "voice on: the camera goes to aircraft near it as they transmit, " + stayText(stay)
                    : "voice on: once held, the camera goes to aircraft near it as they transmit, " +
                          stayText(stay)};
    const auto followed = session_.followed();
    return {followed ? "voice off: the camera stays on " + followed->value() : "voice off"};
}

std::string Controller::voiceText() const {
    if (!voice_) return "off";
    std::string text = "on, " + stayText(voices_.staySeconds());
    if (trackAudio_)
        text += voiceFrom() == VoiceFrom::TrackAudio ? ", TrackAudio connected"
                : voiceFrom() == VoiceFrom::Rdf      ? ", through RDF in EuroScope"
                                                     : ", TrackAudio not connected";
    if (const auto chosen = voiceWaitsFor()) text += "; waits until you stop following " + chosen->value();
    return text;
}

std::optional<rig::Callsign> Controller::voiceWaitsFor() const {
    return voice_ && chosenOverVoice_ ? session_.followed() : std::nullopt;
}

std::vector<std::string> Controller::trackAudio(std::optional<bool> connected) {
    if (!voice_ || !connected || connected == trackAudio_) return {};
    trackAudio_ = connected;
    voices_.forget();
    auto out = voiceFromChanged();
    tellEuroScope(out);
    return out;
}

Controller::VoiceFrom Controller::voiceFrom() const {
    if (!trackAudio_) return VoiceFrom::Unknown;
    if (*trackAudio_) return VoiceFrom::TrackAudio;
    const bool rdf = std::ranges::any_of(
        euroScopes_, [](const auto& es) { return es.second.alive && es.second.transmitting; });
    return rdf ? VoiceFrom::Rdf : VoiceFrom::Nowhere;
}

std::vector<std::string> Controller::voiceFromChanged() {
    if (!voice_ || voiceFrom() == voiceFrom_) return {};
    const auto before = std::exchange(voiceFrom_, voiceFrom());
    switch (voiceFrom_) {
        case VoiceFrom::Unknown:
            return {};
        case VoiceFrom::TrackAudio:
            return {"voice: TrackAudio connected"};
        case VoiceFrom::Rdf:
            return {"voice: TrackAudio isn't connected: listening through RDF in EuroScope"};
        case VoiceFrom::Nowhere:
            if (before == VoiceFrom::TrackAudio)
                return {"voice: TrackAudio closed: the camera stays where it is"};
            if (before == VoiceFrom::Rdf) return {"voice: RDF has gone: the camera stays where it is"};
            return {"voice: TrackAudio isn't running on this PC: start it"};
    }
    throw std::logic_error("[APP-VOICE-FROM] unknown source of voice");
}

void Controller::transmitting(EuroScope& es, const std::optional<std::vector<std::string>>& next,
                              Clock::time_point now) {
    const auto before = std::exchange(es.transmitting, next).value_or(std::vector<std::string>{});
    const auto after = next.value_or(std::vector<std::string>{});
    const auto tell = [&](const std::vector<std::string>& in, const std::vector<std::string>& notIn,
                          bool began) {
        for (const auto& name : in)
            if (const auto callsign = rig::Callsign::parse(name);
                callsign && std::ranges::find(notIn, name) == notIn.end())
                received(session::Transmission{.callsign = *callsign, .began = began}, now);
    };
    tell(before, after, false);
    tell(after, before, true);
}

void Controller::received(const session::Transmission& t, Clock::time_point now) {
    if (voice_) voices_.heard(t, now);
}

bool Controller::voiceCanSee(const rig::Callsign& callsign) const {
    const auto n = std::ranges::find_if(
        nearby_, [&](const sim::Nearby& a) { return rig::Callsign::parse(a.callsign) == callsign; });
    // Beyond the range only an arrival: one flying off would be dropped again at once.
    return n != nearby_.end() && (n->rangeM <= range_.metres() || n->phase == sim::Phase::Approach);
}

std::vector<std::string> Controller::followVoice(Clock::time_point now) {
    if (!voice_ || voiceWaitsFor() || !std::holds_alternative<own::Tracking>(ownership_)) return {};
    const auto next =
        voices_.next(session_.followed(), [&](const rig::Callsign& c) { return voiceCanSee(c); }, now);
    if (!next) return {};
    chosenOverVoice_ = false;
    session_.choose(session::Source::Voice, *next);
    lastTarget_.reset();
    refresh();
    return {"Voice: " + next->value()};
}

std::vector<std::string> Controller::status(Clock::time_point) const {
    std::string target = "none";
    if (const auto& sel = session_.selection(); sel && sel->target) {
        const std::string& cs = sel->target->callsign.value();
        if (sel->target->outOfRange)
            target = cs + ", dropped beyond " + rangeText();
        else if (lastTarget_ && lastTarget_->callsign == cs)
            target = targetLine(*lastTarget_, active_);
        else
            target = cs + ", not reported by " + simName(active_) + " yet";
    }
    return {"camera: " + cameraText(ownership_, active_),
            "view: " + (session_.view() ? viewText(*session_.view()) : simName(active_) + "'s own"),
            "auto-zoom: " + modeName(autoZoom_),
            "cinematic: " + (cinematic_ ? "on, " + speedText(panDegPerSecond_) : "off"),
            "framing: " + framingText(),
            "labels: " + labelText() + (labelsRadar() ? "; in the radar style" : "") +
                (look_ == console::LabelLook::Auto ? "" : "; always the " + modeName(look_) + " look"),
            "target: " + target,
            "range: " + rangeText(),
            "sim: " + simName(active_) + (alive() ? ", connected" : ", not connected"),
            "airport: " + airportText(),
            "voice: " + voiceText()};
}

std::vector<std::string> Controller::received(const protocol::XplaneState& state, Clock::time_point now) {
    // Only a report on the latest intent says whether the plugin knows of `others`.
    if (state.appliedSeq == intent_.seq)
        pluginListsOthers_ = state.others || !intent_.others || state.camera != protocol::CameraHold::HELD;
    pluginDrawsLabels_ = state.drawsLabels.value_or(false);
    return received(Sim::XPlane, fromXplane(state), now);
}

void Controller::received(const protocol::XplaneNearby& nearby) {
    if (active_ != Sim::XPlane || !held(ownership_)) return;
    nearby_.clear();
    for (const protocol::NearbyAircraft& a : nearby.aircraft)
        nearby_.push_back({.callsign = a.callsign,
                           .type = a.aircraftType,
                           .headingDeg = a.headingDeg,
                           .rangeM = a.rangeM,
                           .bearingDeg = a.bearingDeg,
                           .altM = a.altM,
                           .phase = fromWire(a.phase)});
}

std::vector<std::string> Controller::received(Sim from, const sim::Report& report, Clock::time_point now) {
    auto out = heardFrom(from, report, now);
    tellEuroScope(out);
    return out;
}

std::vector<std::string> Controller::received(const protocol::EsRequest& request, Clock::time_point now,
                                              EsPlugin from) {
    std::vector<std::string> out;
    const bool others = !euroScopes().empty();
    EuroScope& es = euroScopes_[from];
    if (!es.alive)
        out.emplace_back(others ? "another EuroScope plugin connected" : "EuroScope plugin connected");
    es.alive = true;
    es.heardAt = now;
    es.flight = request.flight;
    transmitting(es, request.transmitting, now);
    const auto heard = voiceFromChanged();
    tellEuroScope(heard);
    out.insert(out.end(), heard.begin(), heard.end());
    if (!request.request || request.requestId == es.answeredId) return out;
    es.answeredId = request.requestId;
    const auto& r = *request.request;
    out.push_back("EuroScope: " + requestText(r));
    const auto answer = carryOut(r, now);
    out.insert(out.end(), answer.begin(), answer.end());
    es.lines.insert(es.lines.end(), answer.begin(), answer.end());
    return out;
}

// `then` with the view `r` names, or why it names none.
template <class Then>
std::vector<std::string> withViewRef(const protocol::EsCommand& r, Then then) {
    auto ref = viewRefFrom(r);
    if (const auto* why = std::get_if<std::string>(&ref)) return {*why};
    return then(std::get<console::ViewRef>(ref));
}

std::vector<std::string> Controller::carryOut(const protocol::EsCommand& r, Clock::time_point now) {
    switch (r.kind) {
        case protocol::EsRequestKind::ACQUIRE:
            if (!r.view) return acquire(std::nullopt, now);
            return withViewRef(r, [&](const console::ViewRef& v) { return acquire(v, now); });
        case protocol::EsRequestKind::RELEASE:
            return release(now);
        case protocol::EsRequestKind::NONE:
            return clearTarget(session::Source::EuroScope, now);
        case protocol::EsRequestKind::TRACK: {
            const std::string raw = r.callsign.value_or("");
            if (const auto callsign = rig::Callsign::parse(raw))
                return track(*callsign, session::Source::EuroScope, now);
            return {"[APP-ES-CALLSIGN] EuroScope asked to track \"" + raw + "\", which isn't a callsign"};
        }
        case protocol::EsRequestKind::AUTOZOOM:
            if (!r.autoZoom) return {"[APP-ES-AUTOZOOM] EuroScope asked for auto-zoom without saying how"};
            return autoZoom(modeFor(*r.autoZoom), now);
        case protocol::EsRequestKind::CINEMATIC:
            if (!r.cinematic)
                return {"[APP-ES-CINEMATIC] EuroScope asked for cinematic without saying on or off"};
            return cinematic({*r.cinematic, r.panDegPerSecond}, now);
        case protocol::EsRequestKind::UI:
            if (!r.ui) return {"[APP-ES-UI] EuroScope asked for ui without saying on or off"};
            return ui(*r.ui);
        case protocol::EsRequestKind::VOICE:
            if (!r.voice) return {"[APP-ES-VOICE] EuroScope asked for voice without saying on or off"};
            return setVoice({*r.voice, r.voiceStaySeconds});
        case protocol::EsRequestKind::RANGE:
            if (const auto range = session::Range::nauticalMiles(r.rangeNm.value_or(0)))
                return setRange(*range);
            return {"[APP-ES-RANGE] EuroScope asked for a range without a usable distance"};
        case protocol::EsRequestKind::LABEL:
            if (!r.label) return {"[APP-ES-LABEL] EuroScope asked for the label without a setting"};
            return std::visit(Overloaded{[&](console::LabelMode mode) { return showLabel(mode); },
                                         [&](console::LabelLook look) { return setLook(look); },
                                         [&](console::LabelStyle style) { return setStyle(style); }},
                              settingOf(*r.label));
        case protocol::EsRequestKind::POSITION:
            if (!r.latDeg || !r.lonDeg)
                return {"[APP-ES-POSITION] EuroScope asked to move the camera without saying where"};
            return position(console::Position{*r.latDeg, *r.lonDeg, r.altM}, now);
        case protocol::EsRequestKind::POSITION_SAVE:
            return withViewRef(r, [&](const console::ViewRef& v) { return saveView(v); });
        case protocol::EsRequestKind::POSITION_LOAD:
            return withViewRef(r, [&](const console::ViewRef& v) { return loadView(v, now); });
        case protocol::EsRequestKind::POSITION_DEFAULT:
            return withViewRef(r, [&](const console::ViewRef& v) { return defaultView(v); });
        case protocol::EsRequestKind::POSITION_RENAME:
            return withViewRef(r, [&](const console::ViewRef& v) -> std::vector<std::string> {
                const auto newName = session::ViewName::parse(r.newName.value_or(""));
                if (!newName)
                    return {"[APP-ES-RENAME] EuroScope asked to rename a view without a usable new name"};
                return renameView({v, *newName});
            });
        case protocol::EsRequestKind::POSITION_DELETE:
            return withViewRef(r, [&](const console::ViewRef& v) { return deleteView(v); });
        case protocol::EsRequestKind::POSITION_LIST: {
            if (!r.icao) return listViews(std::nullopt);
            const auto icao = session::Icao::parse(*r.icao);
            if (!icao)
                return {"[APP-ES-ICAO] EuroScope named the airport \"" + *r.icao + "\", which isn't an ICAO"};
            return listViews(icao);
        }
        case protocol::EsRequestKind::RESET:
            return reset();
        case protocol::EsRequestKind::STATUS:
            return status(now);
    }
    return {"[APP-ES-KIND] EuroScope sent a request of an unknown kind"};
}

std::vector<std::string> Controller::heardFrom(Sim from, const sim::Report& report, Clock::time_point now) {
    std::vector<std::string> out;
    Heard& h = heard(from);
    h.at = now;
    const protocol::Keys presses = pressesSince(h.keys, report.keys);
    h.keys = report.keys;
    if (!h.alive) {
        h.alive = true;
        // The plugin takes over from MSFS when it is first heard.
        if (from == active_)
            out.push_back(linkName(from) + " connected");
        else if (from == Sim::XPlane)
            switchToXPlane(out);
    }
    if (from != active_) return out;
    if (report.view) simView_ = report.view;
    gaze_ = report.gaze;
    // Reports about an earlier acquire are stale (ADR 0011 rule 3).
    if (report.acquireId == acquireId_) {
        if (report.lastRejection && (!seenRejection_ || *report.lastRejection > *seenRejection_)) {
            seenRejection_ = report.lastRejection;
            apply(own::CameraRejected{*report.lastRejection}, out);
        }
        apply(statusEvent(report.camera), out);
    }
    if (held(ownership_)) {
        std::optional<double> shown;
        if (report.target) shown = report.target->zoom;
        if (!shown && lastTarget_) shown = lastTarget_->zoom;
        press(presses, shown, out);
    }
    neighbours_ = report.neighbours;
    if (report.nearby) nearby_ = *report.nearby;
    if (!held(ownership_)) nearby_.clear();
    if (report.target && report.target->altM)
        trends_.heard(report.target->callsign, *report.target->altM, now);
    for (const sim::Neighbour& n : neighbours_)
        if (!report.target || n.callsign != report.target->callsign) trends_.heard(n.callsign, n.altM, now);
    simTime_ = report.time;
    confirm(report, out);
    checkRange(report, now, out);
    noticeTargetChange(report, out);
    return out;
}

std::vector<std::string> Controller::showLabel(console::LabelMode mode) {
    // With no MSFS this isn't Windows, which is all that can draw it (ADR 0016 rule 2).
    if (idleSim_ != Sim::Msfs && mode != console::LabelMode::Off) return {"labels: only on Windows so far"};
    if (label_ == mode) return {"labels already " + modeName(mode)};
    label_ = mode;
    refresh();
    switch (mode) {
        case console::LabelMode::Off:
            return {"labels off"};
        case console::LabelMode::On:
            return {"labels on: shown on the aircraft followed"};
        case console::LabelMode::Active:
            return {
                "labels active: shown on every aircraft in view that isn't parked, within 3 nm of the "
                "camera, or 10 nm in the air"};
        case console::LabelMode::All:
            return {
                "labels all: shown on every aircraft in view within 3 nm of the camera, or 10 nm in the air"};
    }
    throw std::invalid_argument("[APP-LABEL] unknown label mode");
}

std::vector<std::string> Controller::setLook(console::LabelLook look) {
    if (look_ == look) return {"labels already " + modeName(look)};
    look_ = look;
    switch (look) {
        case console::LabelLook::Auto:
            return {"labels auto: dark when it is night in the sim"};
        case console::LabelLook::Day:
            return {"labels day: light at any time"};
        case console::LabelLook::Night:
            return {"labels night: dark at any time"};
    }
    throw std::invalid_argument("[APP-LABEL-LOOK] unknown label look");
}

std::vector<std::string> Controller::setStyle(console::LabelStyle style) {
    if (idleSim_ != Sim::Msfs) return {"labels: only on Windows so far"};
    const bool wasOff = label_ == console::LabelMode::Off;
    if (style_ == style && !wasOff) return {"labels already " + modeName(style)};
    style_ = style;
    // Asking for a style asks to see it.
    if (wasOff) label_ = console::LabelMode::On;
    const std::string where = wasOff ? "; shown on the aircraft followed" : "";
    switch (style) {
        case console::LabelStyle::Card:
            return {"labels card: airline, route, type, altitude and distance" + where};
        case console::LabelStyle::Radar:
            return {
                "labels radar: wake category, altitude in hundreds of feet, type and distance from the "
                "camera" +
                where};
    }
    throw std::invalid_argument("[APP-LABEL-STYLE] unknown label style");
}

std::string Controller::labelSettings() const {
    return modeName(style_) + " " + modeName(label_) + " " + modeName(look_);
}

void Controller::restoreLabels(const std::string& settings) {
    std::istringstream words(settings);
    for (std::string word; words >> word;) {
        for (const auto style : {console::LabelStyle::Card, console::LabelStyle::Radar})
            if (modeName(style) == word) style_ = style;
        for (const auto look : {console::LabelLook::Auto, console::LabelLook::Day, console::LabelLook::Night})
            if (modeName(look) == word) look_ = look;
        // Only Windows can draw them, as `showLabel` says.
        if (idleSim_ != Sim::Msfs) continue;
        for (const auto mode : {console::LabelMode::Off, console::LabelMode::On, console::LabelMode::Active,
                                console::LabelMode::All})
            if (modeName(mode) == word) label_ = mode;
    }
}

void Controller::setMap(const protocol::UiMap& map, std::vector<std::string>& out) {
    const auto& ranges = map.rangesNm;
    const auto usable = [](double nm) { return nm >= kShortestMapNm && nm <= kLongestMapNm; };
    // Each longer than the one before, which leaves out two alike.
    const bool ordered = std::ranges::adjacent_find(ranges, std::ranges::greater_equal{}) == ranges.end();
    if (ranges.size() != kMapRanges || !std::ranges::all_of(ranges, usable) || !ordered ||
        std::ranges::find(ranges, map.rangeNm) == ranges.end()) {
        out.push_back("the map's ranges must be four different distances from 0.5 to 40 NM");
        return;
    }
    map_ = map;
}

std::string Controller::mapSettings() const {
    std::string text;
    for (const double nm : map_.rangesNm) text += typed(nm) + " ";
    return text + typed(map_.rangeNm) + (map_.shown ? " shown" : " hidden");
}

void Controller::restoreMap(const std::string& settings) {
    std::istringstream words(settings);
    protocol::UiMap map = map_;
    map.rangesNm.assign(kMapRanges, 0);
    for (double& nm : map.rangesNm) words >> nm;
    std::string shown;
    if (!(words >> map.rangeNm >> shown)) return;
    map.shown = shown != "hidden";
    std::vector<std::string> refused;
    setMap(map, refused);
}

std::string Controller::themeSetting() const { return themeName(theme_); }

void Controller::restoreTheme(const std::string& setting) {
    for (const auto theme : {protocol::UiTheme::SYSTEM, protocol::UiTheme::LIGHT, protocol::UiTheme::DARK})
        if (themeName(theme) == setting) theme_ = theme;
}

std::vector<std::string> Controller::labelsMissing() {
    std::optional<std::string> note;
    if (labelsOthers() && active_ == Sim::XPlane && !pluginListsOthers_)
        note =
            "only the aircraft followed has a label: Spyglass's X-Plane plugin is an older one. Install the "
            "one that came with this Spyglass, and restart X-Plane";
    const bool isNew = note && note != labelNote_;
    labelNote_ = std::move(note);
    if (!isNew) return {};
    return {"labels: " + *labelNote_};
}

bool Controller::labelsNight(label::Utc now) const {
    if (look_ != console::LabelLook::Auto) return look_ == console::LabelLook::Night;
    return simView_ && label::isNight(simView_->latDeg, simView_->lonDeg, simTime_.value_or(now));
}

const protocol::EsFlight* Controller::euroScopePlan(const std::string& callsign,
                                                    bool (*has)(const protocol::EsFlight&)) const {
    for (const auto& [plugin, es] : euroScopes_)
        if (es.flight && es.flight->callsign == callsign && has(*es.flight)) return &*es.flight;
    return nullptr;
}

const protocol::EsFlight* Controller::euroScopeRoute(const std::string& callsign) const {
    return euroScopePlan(callsign, [](const protocol::EsFlight& f) { return f.origin || f.destination; });
}

std::optional<std::string> Controller::planWanted() const {
    const auto followed = session_.followed();
    const bool labels = label_ != console::LabelMode::Off;
    if (!followed || (!labels && !uiShown())) return std::nullopt;
    if (euroScopeRoute(followed->value())) {
        if (!labels) return std::nullopt;  // The window shows only the route.
        // The radar style shows the wake category, and neither the route nor the airline.
        if (labelsRadar() &&
            euroScopePlan(followed->value(), [](const protocol::EsFlight& f) { return f.wake.has_value(); }))
            return std::nullopt;
        // EuroScope's plan has no remarks, which may say who it is when the airline isn't known.
        if (!labelsRadar() && label::airlineOf(followed->value())) return std::nullopt;
    }
    return followed->value();
}

void Controller::planAnswered(std::string callsign, vatsim::Answer answer) {
    vatsimFor_ = std::move(callsign);
    vatsim_ = std::move(answer);
}

std::string Controller::labelText() const {
    const std::string mode = modeName(label_);
    if (label_ == console::LabelMode::Off) return mode;
    const auto followed = session_.followed();
    if (!followed) return mode;
    const std::string& cs = followed->value();
    const auto route = [&](const std::string& from, const std::string& to) {
        return mode + ", " + (from.empty() ? "?" : from) + " to " + (to.empty() ? "?" : to);
    };
    if (const auto* es = euroScopeRoute(cs))
        return route(es->origin.value_or(""), es->destination.value_or("")) + " (from EuroScope)";
    if (vatsimFor_ != cs) return mode + ", looking up the route";
    return std::visit(
        Overloaded{
            [&](const vatsim::Looking&) { return mode + ", looking up the route"; },
            [&](const vatsim::NoPlan&) {
                return mode + ", with no route: neither EuroScope nor VATSIM has a flight plan for " + cs;
            },
            [&](const vatsim::Failure& f) {
                return mode + ", with no route: VATSIM's data can't be read (" + f.detail + ")";
            },
            [&](const vatsim::Plan& p) {
                if (p.origin.empty() && p.destination.empty())
                    return mode + ", with no route: " + cs + "'s flight plan on VATSIM has none";
                return route(p.origin, p.destination) + " (from VATSIM)";
            },
        },
        vatsim_);
}

const protocol::TargetReport* Controller::labelled() const {
    const auto followed = session_.followed();
    if (!labelsWanted() || !followed || !lastTarget_) return nullptr;
    const protocol::TargetReport& t = *lastTarget_;
    if (t.callsign != followed->value() || t.state != protocol::TargetState::TRACKING || !t.rangeM ||
        !(*t.rangeM > 0) || !t.rightShare || !t.upShare)
        return nullptr;
    return &t;
}

label::Flight Controller::flightOf(const protocol::TargetReport& t) const {
    label::Flight flight{.callsign = t.callsign, .origin = {}, .destination = {}, .aircraftType = {}};
    if (t.aircraftType) flight.aircraftType = *t.aircraftType;
    // A flight plan's type wins over the sim's, which may show another model in its place, and EuroScope's
    // plan over VATSIM's data, which is a little older.
    const auto* plan = vatsimFor_ == t.callsign ? std::get_if<vatsim::Plan>(&vatsim_) : nullptr;
    if (plan) {
        flight.radioCallsign = plan->radioCallsign;
        flight.operatorCode = plan->operatorCode;
        flight.wake = plan->wake;
    }
    if (plan && !plan->aircraftType.empty()) flight.aircraftType = plan->aircraftType;
    if (const auto* es =
            euroScopePlan(t.callsign, [](const protocol::EsFlight& f) { return f.aircraftType.has_value(); }))
        flight.aircraftType = *es->aircraftType;
    if (const auto* es =
            euroScopePlan(t.callsign, [](const protocol::EsFlight& f) { return f.wake.has_value(); }))
        flight.wake = *es->wake;
    if (const auto* es = euroScopeRoute(t.callsign)) {
        if (es->origin) flight.origin = *es->origin;
        if (es->destination) flight.destination = *es->destination;
    } else if (plan) {
        flight.origin = plan->origin;
        flight.destination = plan->destination;
    }
    return flight;
}

std::optional<label::Label> Controller::label() const {
    const auto* t = labelled();
    if (!t || labelsRadar()) return std::nullopt;
    return label::Label{.card = label::cardFor(flightOf(*t), *t->rangeM, t->altM), .spot = spotOf(*t)};
}

bool Controller::labelsWanted() const {
    return label_ != console::LabelMode::Off && std::holds_alternative<own::Tracking>(ownership_);
}

bool Controller::nearbyWanted() const {
    return (voice_ || uiShown() || deckNearby()) && std::holds_alternative<own::Tracking>(ownership_);
}

bool Controller::deckNearby() const {
    return std::any_of(decks_.begin(), decks_.end(), [](const Deck& d) { return d.alive && d.nearby; });
}

std::optional<double> Controller::nearbyNm() const {
    if (!nearbyWanted()) return std::nullopt;
    const bool mapped = phoneShown_ || (windowShown_ && map_.shown);
    return std::max(kNearbyNm, mapped ? map_.rangeNm * kMapReach : 0);
}

bool Controller::routesWanted() const {
    return uiShown() && std::holds_alternative<own::Tracking>(ownership_) && !nearby_.empty();
}

bool Controller::neighboursWanted() const { return labelsOthers() && labelsWanted(); }

std::vector<const sim::Neighbour*> Controller::othersLabelled() const {
    std::vector<const sim::Neighbour*> others;
    if (!neighboursWanted()) return others;
    const auto followed = session_.followed();
    for (const sim::Neighbour& n : neighbours_) {
        if (followed && n.callsign == followed->value()) continue;
        if (label_ == console::LabelMode::Active && !n.active) continue;
        others.push_back(&n);
    }
    return others;
}

std::vector<label::Tag> Controller::tags(const PlanOf& plan) const {
    std::vector<label::Tag> tags;
    if (labelsRadar()) return tags;
    for (const sim::Neighbour* n : othersLabelled())
        tags.push_back(label::tagFor(::spyglass::app::flightOf(*n, plan(n->callsign)), n->altM, spotOf(*n)));
    return tags;
}

std::vector<label::RadarTag> Controller::radarTags(const PlanOf& plan) const {
    std::vector<label::RadarTag> tags;
    if (!labelsRadar()) return tags;
    if (const auto* t = labelled())
        tags.push_back(
            label::radarTagFor(flightOf(*t), *t->rangeM, t->altM, trends_.of(t->callsign), spotOf(*t), true));
    for (const sim::Neighbour* n : othersLabelled())
        tags.push_back(label::radarTagFor(::spyglass::app::flightOf(*n, plan(n->callsign)), n->rangeM,
                                          n->altM, trends_.of(n->callsign), spotOf(*n), false));
    return tags;
}

std::optional<protocol::XplaneLabels> Controller::xplaneLabels(const PlanOf& plan, bool night,
                                                               Clock::time_point now) {
    if (!xplaneDrawsLabels()) {
        labelsSent_.reset();
        return std::nullopt;
    }
    protocol::XplaneLabels next{.flights = {},
                                .night = night,
                                .seq = labelsSent_ ? labelsSent_->seq + 1 : 0,
                                .style = std::nullopt,
                                .type = protocol::XplaneLabelsType::XPLANE_LABELS,
                                .v = protocol::schema::kLinkVersion};
    if (labelsWanted()) {
        next.style = labelsRadar() ? protocol::LabelStyle::RADAR : protocol::LabelStyle::CARD;
        if (const auto* t = labelled()) next.flights.push_back(toWire(flightOf(*t)));
        for (const sim::Neighbour* n : othersLabelled())
            next.flights.push_back(toWire(::spyglass::app::flightOf(*n, plan(n->callsign))));
        // They come nearest first, which changes all the time.
        std::ranges::sort(next.flights, {}, &protocol::LabelFlight::callsign);
    }
    if (labelsSent_ && sameContent(next, *labelsSent_) && now - labelsSentAt_ < kIntentResend)
        return std::nullopt;
    labelsSent_ = next;
    labelsSentAt_ = now;
    return next;
}

std::vector<std::string> Controller::reset() {
    if (nudgeRightSteps_ == 0 && nudgeUpSteps_ == 0) return {"framing already centred"};
    nudgeRightSteps_ = 0;
    nudgeUpSteps_ = 0;
    refresh();
    return {"framing reset: centred"};
}

void Controller::press(const protocol::Keys& p, std::optional<double> shownZoom,
                       std::vector<std::string>& out) {
    // Looking left moves the camera left, so the target moves right on screen; looking down moves it up.
    const std::int64_t right = p.lookLeft - p.lookRight;
    const std::int64_t up = p.lookDown - p.lookUp;
    const double zoomBy = std::pow(kZoomStep, static_cast<double>(p.zoomIn - p.zoomOut));
    if (right == 0 && up == 0 && zoomBy == 1) return;
    if (!session_.followed()) {
        moveView(static_cast<double>(-right) * kLookStepDeg, static_cast<double>(-up) * kLookStepDeg, zoomBy,
                 out);
    } else {
        nudgeRightSteps_ = nudgedBy(nudgeRightSteps_, right);
        nudgeUpSteps_ = nudgedBy(nudgeUpSteps_, up);
        // A zoom key takes the zoom from auto-zoom, as an operator takes the zoom rocker, from where it is.
        std::optional<double> from;
        if (zoomBy != 1 && autoZoom_ != console::AutoZoomMode::Off) {
            out.push_back("auto-zoom off: the zoom keys have the zoom; autozoom " + modeName(autoZoom_) +
                          " gives it back");
            autoZoom_ = console::AutoZoomMode::Off;
            from = shownZoom;
        }
        moveView(0, 0, zoomBy, out, from);
    }
    refresh();
}

void Controller::moveView(double headingByDeg, double pitchByDeg, double zoomBy,
                          std::vector<std::string>& out, std::optional<double> fromZoom) {
    const auto& view = session_.view();
    if (!view) return;
    double heading = std::fmod(view->aim().headingDeg + headingByDeg, 360.0);
    if (heading < 0) heading += 360.0;
    if (heading >= 360.0) heading -= 360.0;
    const double pitch = std::clamp(view->aim().pitchDeg + pitchByDeg, -90.0, 90.0);
    const double zoom = std::clamp(fromZoom.value_or(view->zoom()) * zoomBy, kMinViewZoom, rig::kMaxAutoZoom);
    const auto moved = session::View::make(view->camera(), {heading, pitch}, zoom);
    if (!moved) {
        out.push_back(format("[APP-KEYS] can't turn the view to heading %.1f, pitch %.1f, zoom %.1f", heading,
                             pitch, zoom));
        return;
    }
    session_.moveTo(*moved);
}

std::optional<double> Controller::share() const { return shareFor(autoZoom_); }

protocol::Nudge Controller::nudge() const {
    return {nudgeShare(nudgeRightSteps_), nudgeShare(nudgeUpSteps_)};
}

std::string Controller::framingText() const {
    // The unit goes after the first number only: "moved 4% of the width right, 2% up".
    std::string moved;
    const char* unit = " of the width";
    if (nudgeRightSteps_ != 0) {
        moved = nudgeText(nudgeRightSteps_, unit, "right", "left");
        unit = "";
    }
    if (nudgeUpSteps_ != 0)
        moved += (moved.empty() ? "" : ", ") + nudgeText(nudgeUpSteps_, unit, "up", "down");
    std::string text = moved.empty() ? "centred" : "moved " + moved;
    if (const auto s = share()) text += format(", wingspan fills %.0f%% of the width", *s * 100);
    return text;
}

void Controller::switchToXPlane(std::vector<std::string>& out) {
    const bool wasHolding = holding();
    const bool msfsAlive = heard(Sim::Msfs).alive;
    if (wasHolding) {
        std::vector<std::string> ignored;
        apply(own::ReleaseRequested{}, ignored);
        session_.forgetView();
    }
    active_ = Sim::XPlane;
    pending_.reset();
    lastTarget_.reset();
    refresh();
    if (wasHolding)
        out.emplace_back(
            "X-Plane plugin connected: using X-Plane, and MSFS's camera is released. Type acquire to "
            "take X-Plane's");
    else if (msfsAlive)
        out.emplace_back("X-Plane plugin connected: using X-Plane instead of MSFS");
    else
        out.emplace_back("X-Plane plugin connected");
}

std::vector<std::string> Controller::tick(Clock::time_point now) {
    auto out = ticked(now);
    tellEuroScope(out);
    for (auto& [plugin, es] : euroScopes_) {
        if (!es.alive || now - es.heardAt <= kEuroScopeSilence) continue;
        es.alive = false;
        es.flight.reset();
        transmitting(es, std::nullopt, now);
        // EuroScope is one source however many run, so its target stays while another is heard.
        out.push_back(euroScopes().empty()
                          ? euroScopeGone()
                          : "a EuroScope plugin stopped answering: another is still connected");
        const auto heard = voiceFromChanged();
        tellEuroScope(heard);
        out.insert(out.end(), heard.begin(), heard.end());
    }
    if (browserAlive_ && now - browserHeardAt_ > kBrowserSilence) {
        const auto closed = browserClosed();
        out.insert(out.end(), closed.begin(), closed.end());
    }
    for (const auto which : {DeckKind::StreamDeck, DeckKind::StreamDock}) {
        const Deck& deck = decks_[static_cast<std::size_t>(which)];
        if (deck.alive && now - deck.heardAt > kDeckSilence) deckClosed(which);
    }
    const auto moved = followVoice(now);
    out.insert(out.end(), moved.begin(), moved.end());
    // The camera may have been taken or lost since the last intent.
    if (nearbyNm() != intent_.nearbyNm) refresh();
    return out;
}

std::string Controller::euroScopeGone() {
    const auto dropped = dropTargetOf(session::Source::EuroScope);
    if (!dropped) return "EuroScope plugin stopped answering";
    return "EuroScope plugin stopped answering: no longer following " + *dropped;
}

std::optional<std::string> Controller::dropTargetOf(session::Source source) {
    const auto& sel = session_.selection();
    std::optional<std::string> callsign;
    if (sel && sel->source == source && sel->target) callsign = sel->target->callsign.value();
    session_.sourceGone(source);
    if (!callsign) return std::nullopt;
    lastTarget_.reset();
    refresh();
    return callsign;
}

std::vector<std::string> Controller::received(const protocol::BrowserSelection& s, Clock::time_point now) {
    std::vector<std::string> out;
    if (!browserGreeted_) out.emplace_back("Browser extension connected");
    browserGreeted_ = true;
    browserAlive_ = true;
    browserHeardAt_ = now;
    const bool broken = s.reader == protocol::BrowserReader::BROKEN;
    if (broken && !browserBroken_)
        out.push_back("[APP-BROWSER-READER] the browser extension can't read the aircraft selected on " +
                      s.site.value_or("its website") + ": check that website in the extension's settings");
    browserBroken_ = broken;
    if (broken || s.callsign == browserSelected_) return out;
    browserSelected_ = s.callsign;
    if (!s.callsign) {
        if (const auto dropped = dropTargetOf(session::Source::Browser))
            out.push_back("Browser: none: no longer following " + *dropped);
        return out;
    }
    const auto callsign = rig::Callsign::parse(*s.callsign);
    if (!callsign) {
        out.push_back("[APP-BROWSER-CALLSIGN] the browser selected \"" + *s.callsign +
                      "\", which isn't a callsign");
        return out;
    }
    out.push_back("Browser: track " + callsign->value());
    const auto answer = track(*callsign, session::Source::Browser, now);
    out.insert(out.end(), answer.begin(), answer.end());
    return out;
}

std::vector<std::string> Controller::received(const protocol::BrowserRequest& r, Clock::time_point now) {
    std::vector<std::string> out;
    std::vector<std::string> answers;
    const auto take = [&](const std::string& what, const std::vector<std::string>& answer) {
        out.push_back("Browser: " + what);
        out.insert(out.end(), answer.begin(), answer.end());
        answers.insert(answers.end(), answer.begin(), answer.end());
    };
    const auto withView = [&](const char* what, const protocol::BrowserView& v, const auto& then) {
        const auto icao = session::Icao::parse(v.icao);
        const auto name = session::ViewName::parse(v.name);
        const std::string text = std::string(what) + " " + v.icao + " " + v.name;
        if (!icao || !name)
            take(text, {"[APP-BROWSER-VIEW] the browser named a view Spyglass can't have saved"});
        else
            take(text, then(console::ViewRef{icao, *name}));
    };
    if (r.hold) take(*r.hold ? "acquire" : "release", *r.hold ? acquire(std::nullopt, now) : release(now));
    if (r.load) withView("go to", *r.load, [&](const console::ViewRef& v) { return loadView(v, now); });
    if (r.save) withView("save", *r.save, [&](const console::ViewRef& v) { return saveView(v); });
    if (r.autoZoom) {
        const auto mode = modeFor(*r.autoZoom);
        take("autozoom " + modeName(mode), autoZoom(mode, now));
    }
    if (r.label) {
        const auto mode = modeFor(*r.label);
        take("labels " + modeName(mode), showLabel(mode));
    }
    browserAnswer_ = answers.empty() ? std::nullopt : std::optional(answers.back());
    browserAnsweredAt_ = now;
    return out;
}

void Controller::turn(std::int64_t right, std::int64_t up, std::int64_t in, std::vector<std::string>& out) {
    if (!held(ownership_)) return;
    const auto presses = [](std::int64_t n) { return std::max<std::int64_t>(n, 0); };
    press({.lookDown = presses(-up),
           .lookLeft = presses(-right),
           .lookRight = presses(right),
           .lookUp = presses(up),
           .zoomIn = presses(in),
           .zoomOut = presses(-in)},
          lastTarget_ ? lastTarget_->zoom : std::nullopt, out);
}

std::vector<std::string> Controller::received(const protocol::DeckRequest& r, Clock::time_point now,
                                              DeckKind from) {
    std::vector<std::string> out;
    const std::string name = from == DeckKind::StreamDeck ? "Stream Deck" : "Stream Dock";
    Deck& deck = decks_[static_cast<std::size_t>(from)];
    if (!deck.greeted) out.push_back(name + " connected");
    deck = {.alive = true, .greeted = true, .nearby = r.nearby, .heardAt = now};
    if (r.command) {
        out.push_back(name + ": " + *r.command);
        const auto parsed = console::parse(*r.command);
        const auto* wanted = std::get_if<console::Command>(&parsed);
        if (const auto* usage = std::get_if<console::Usage>(&parsed)) {
            out.push_back("[APP-DECK-COMMAND] " + usage->message);
        } else if (wanted && std::holds_alternative<console::Quit>(*wanted)) {
            out.push_back("[APP-DECK-QUIT] the " + name + " can't close Spyglass");
        } else if (wanted) {
            const auto answer = command(*wanted, now);
            out.insert(out.end(), answer.begin(), answer.end());
        }
    }
    if (r.press) turn(r.press->lookRight, r.press->lookUp, r.press->zoomIn, out);
    return out;
}

void Controller::deckClosed(DeckKind which) {
    Deck& deck = decks_[static_cast<std::size_t>(which)];
    deck.alive = false;
    deck.nearby = false;
    if (!deckAlive()) deckSent_.reset();
}

bool Controller::deckAlive() const {
    return std::any_of(decks_.begin(), decks_.end(), [](const Deck& d) { return d.alive; });
}

protocol::BrowserCamera Controller::cameraState() const {
    if (held(ownership_)) return protocol::BrowserCamera::HELD;
    return holding() ? protocol::BrowserCamera::ASKING : protocol::BrowserCamera::FREE;
}

std::optional<protocol::DeckFollowing> Controller::deckFollowing() const {
    const auto followed = session_.followed();
    if (!followed) return std::nullopt;
    protocol::DeckFollowing f{.aircraftType = std::nullopt,
                              .callsign = followed->value(),
                              .distanceNm = std::nullopt,
                              .found = false,
                              .phase = std::nullopt};
    if (lastTarget_ && lastTarget_->callsign == f.callsign) {
        f.aircraftType = lastTarget_->aircraftType;
        f.phase = lastTarget_->phase;
        if (lastTarget_->rangeM) f.distanceNm = shownNm(*lastTarget_->rangeM);
        f.found = held(ownership_) && lastTarget_->state == protocol::TargetState::TRACKING;
    }
    return f;
}

std::optional<double> Controller::shownZoom() const {
    std::optional<double> zoom;
    if (held(ownership_) && session_.view()) zoom = session_.view()->zoom();
    const auto f = deckFollowing();
    if (f && f->found && lastTarget_->zoom) zoom = lastTarget_->zoom;
    return zoom ? std::optional(std::round(*zoom * 10) / 10) : std::nullopt;
}

std::optional<protocol::DeckStatus> Controller::deckStatus(Clock::time_point now) {
    if (!deckAlive()) return std::nullopt;
    if (deckSent_ && now - deckCheckedAt_ < kDeckStatusEvery) return std::nullopt;
    deckCheckedAt_ = now;
    const auto here = airportAtCamera();
    protocol::DeckStatus next{
        .airport = here ? std::optional(here->value()) : std::nullopt,
        .at = viewHeld(),
        .autoZoom = toBrowser(autoZoom_),
        .camera = cameraState(),
        .cinematic = cinematic_,
        .following = std::nullopt,
        .label = toBrowser(label_),
        .labelLook = toDeck(look_),
        .labelStyle = labelsRadar() ? protocol::LabelStyle::RADAR : protocol::LabelStyle::CARD,
        .moved = nudgeRightSteps_ != 0 || nudgeUpSteps_ != 0,
        .nearby = {},
        .seq = deckSent_ ? deckSent_->seq : 0,
        .sim = alive(),
        .type = protocol::DeckStatusType::DECK_STATUS,
        .v = protocol::schema::kLinkVersion,
        .views = {},
        .zoom = std::nullopt};
    next.following = deckFollowing();
    next.zoom = shownZoom();
    for (const auto& v : browserViews())
        next.views.push_back({.headingDeg = v.headingDeg, .icao = v.icao, .name = v.name});
    if (deckNearby() && nearbyWanted())
        for (const sim::Nearby& n : nearby_)
            if (next.nearby.size() < kDeckMaxNearby && n.rangeM <= kNearbyNm * kMetresPerNm)
                next.nearby.push_back(
                    {.aircraftType = n.type,
                     .callsign = n.callsign,
                     .distanceNm = shownNm(n.rangeM),
                     .headingDeg = n.headingDeg ? std::optional(wholeHeading(*n.headingDeg)) : std::nullopt,
                     .phase = sim::wirePhase(n.phase)});
    if (deckSent_ && now - deckSentAt_ < kDeckStatusResend && link::encode(next) == link::encode(*deckSent_))
        return std::nullopt;
    if (deckSent_) ++next.seq;
    deckSentAt_ = now;
    deckSent_ = std::move(next);
    return deckSent_;
}

void Controller::windowShown(bool window, bool phone) {
    if ((window && !windowShown_) || (phone && !phoneShown_)) {
        uiSent_.reset();
        uiNearbyAt_.reset();
    }
    windowShown_ = window;
    phoneShown_ = phone;
}

std::vector<std::string> Controller::received(const protocol::UiRequest& r, Clock::time_point now,
                                              UiFrom from) {
    std::vector<std::string> out;
    if (r.command) {
        const auto parsed = console::parse(*r.command);
        if (const auto* usage = std::get_if<console::Usage>(&parsed)) out.push_back(usage->message);
        if (const auto* wanted = std::get_if<console::Command>(&parsed)) {
            // Until the window can send and take a zip's contents (ADR 0021 rule 5).
            const bool shares = std::holds_alternative<console::ImportViews>(*wanted) ||
                                std::holds_alternative<console::ExportViews>(*wanted);
            const bool onPc = std::holds_alternative<console::Ui>(*wanted) ||
                              std::holds_alternative<console::Phone>(*wanted) ||
                              std::holds_alternative<console::Quit>(*wanted);
            if (from == UiFrom::Phone && (shares || onPc))
                out.push_back("that can only be done on your PC");
            else if (shares)
                out.push_back("views can only be shared from the terminal so far");
            else
                out = command(*wanted, now);
        }
    }
    if (r.press) turn(r.press->lookRight, r.press->lookUp, r.press->zoomIn, out);
    if (r.map) setMap({.rangeNm = r.map->rangeNm, .rangesNm = r.map->rangesNm, .shown = r.map->shown}, out);
    if (r.theme && from == UiFrom::Window) theme_ = *r.theme;
    uiAnswer_ = protocol::UiAnswer{.id = r.id, .lines = out};
    if (r.command) out.insert(out.begin(), (from == UiFrom::Phone ? "Phone: " : "Window: ") + *r.command);
    return out;
}

std::optional<protocol::UiState> Controller::uiState(Clock::time_point now, const PlanOf& plan) {
    if (!uiShown() || (uiSent_ && now - uiCheckedAt_ < kUiStateEvery)) return std::nullopt;
    uiCheckedAt_ = now;
    const auto here = airportAtCamera();
    const auto at = esCamera();
    protocol::UiState next{
        .airport = here ? std::optional(here->value()) : std::nullopt,
        .answer = uiAnswer_,
        .at = viewHeld(),
        .autoZoom = toBrowser(autoZoom_),
        .camera = cameraState(),
        .cameraAt = std::nullopt,
        .cinematic = cinematic_,
        .euroScope = !euroScopes().empty(),
        .following = std::nullopt,
        .label = toBrowser(label_),
        .labelLook = toDeck(look_),
        .labelNote = labelNote_,
        .labelStyle = labelsRadar() ? protocol::LabelStyle::RADAR : protocol::LabelStyle::CARD,
        .lost = std::nullopt,
        .map = map_,
        .moved = nudgeRightSteps_ != 0 || nudgeUpSteps_ != 0,
        .nearby = {},
        .panDegPerSecond = panDegPerSecond_,
        .phone = phoneNow(now),
        .rangeNm = range_.nm(),
        .seq = uiSent_ ? uiSent_->seq : 0,
        .sim = std::nullopt,
        .theme = theme_,
        .type = protocol::UiStateType::UI_STATE,
        .v = protocol::schema::kLinkVersion,
        .views = {},
        .zoom = shownZoom()};
    if (alive()) next.sim = active_ == Sim::Msfs ? protocol::UiSim::MSFS : protocol::UiSim::XPLANE;
    if (const auto* lost = std::get_if<own::Lost>(&ownership_)) next.lost = lossText(lost->reason, active_);
    // As a pilot typed it, a code can be anything, and the schema takes up to four characters.
    const auto known = [](std::string_view code) {
        return code.empty() || code.size() > 4 ? std::nullopt : std::optional(std::string(code));
    };
    if (at) {
        // Rounded: while it follows an aircraft they change with every frame.
        const sim::Gaze gaze = gaze_.value_or(
            sim::Gaze{at->headingDeg, rig::viewWidthDeg(rig::kViewWidthPerRange, shownZoom().value_or(1))});
        next.cameraAt = protocol::UiCameraAt{
            .headingDeg = std::fmod(std::fmod(std::round(gaze.headingDeg), 360) + 360, 360),
            .latDeg = at->latDeg,
            .lonDeg = at->lonDeg,
            .widthDeg = std::max(0.5, std::round(gaze.widthDeg * 2) / 2)};
    }
    if (const auto f = deckFollowing()) {
        next.following = protocol::UiFollowing{.aircraftType = f->aircraftType,
                                               .altitudeFt = std::nullopt,
                                               .callsign = f->callsign,
                                               .destination = std::nullopt,
                                               .distanceNm = f->distanceNm,
                                               .found = f->found,
                                               .origin = std::nullopt,
                                               .phase = f->phase};
        if (lastTarget_ && lastTarget_->callsign == f->callsign) {
            next.following->altitudeFt = shownFeet(lastTarget_->altM);
            const label::Flight flight = flightOf(*lastTarget_);
            next.following->aircraftType = known(flight.aircraftType);
            next.following->origin = known(flight.origin);
            next.following->destination = known(flight.destination);
        }
    }
    for (const auto& v : browserViews()) {
        const auto icao = session::Icao::parse(v.icao);
        const auto byDefault = icao ? views_.defaultView(*icao) : std::nullopt;
        next.views.push_back({.headingDeg = v.headingDeg,
                              .icao = v.icao,
                              .isDefault = byDefault && byDefault->value() == v.name,
                              .latDeg = v.latDeg,
                              .lonDeg = v.lonDeg,
                              .name = v.name});
    }
    // They move all the time, and need not make a new state each time.
    if (!nearbyWanted())
        uiNearby_.clear();
    else if (!uiNearbyAt_ || uiNearby_.empty() || now - *uiNearbyAt_ >= kUiNearbyEvery) {
        uiNearby_ = nearby_;
        uiNearbyAt_ = now;
    }
    for (const sim::Nearby& n : uiNearby_) {
        if (next.nearby.size() == kDeckMaxNearby) break;
        // A plan's type wins over the sim's, as for the labels.
        const vatsim::Plan* filed = plan ? plan(n.callsign) : nullptr;
        const auto type = filed ? known(filed->aircraftType) : std::nullopt;
        next.nearby.push_back(
            {.aircraftType = type ? type : n.type,
             .altitudeFt = shownFeet(n.altM),
             .bearingDeg = std::round(n.bearingDeg * 10) / 10,
             .callsign = n.callsign,
             .destination = filed ? known(filed->destination) : std::nullopt,
             .distanceNm = std::round(n.rangeM / kMetresPerNm * 100) / 100,
             .headingDeg = n.headingDeg ? std::optional(wholeHeading(*n.headingDeg)) : std::nullopt,
             .origin = filed ? known(filed->origin) : std::nullopt,
             .phase = sim::wirePhase(n.phase)});
    }
    if (uiSent_ && link::encode(next) == link::encode(*uiSent_)) return std::nullopt;
    if (uiSent_) ++next.seq;
    uiSent_ = std::move(next);
    return uiSent_;
}

std::vector<protocol::BrowserSavedView> Controller::browserViews() const {
    std::vector<protocol::BrowserSavedView> out;
    const auto add = [&](const session::AirportViews& at) {
        for (const auto& v : at.views)
            if (out.size() < kBrowserMaxViews)
                out.push_back({.headingDeg = v.view.aim().headingDeg,
                               .icao = at.icao.value(),
                               .latDeg = v.view.camera().latDeg,
                               .lonDeg = v.view.camera().lonDeg,
                               .name = v.name.value()});
    };
    const auto here = airport(std::nullopt);
    if (const auto* at = here ? views_.at(*here) : nullptr) add(*at);
    for (const auto& at : views_.airports())
        if (at.icao != here) add(at);
    return out;
}

std::optional<protocol::BrowserCameraAt> Controller::browserCamera() const {
    const auto at = esCamera();
    if (!at) return std::nullopt;
    const auto followed = session_.followed();
    return protocol::BrowserCameraAt{.following = followed ? std::optional(followed->value()) : std::nullopt,
                                     .headingDeg = at->headingDeg,
                                     .latDeg = at->latDeg,
                                     .lonDeg = at->lonDeg};
}

std::optional<protocol::BrowserView> Controller::viewHeld() const {
    if (!held(ownership_) || !session_.view()) return std::nullopt;
    const auto camera = session_.view()->camera();
    std::optional<protocol::BrowserView> nearest;
    double nearestM = kAtViewM;
    for (const auto& at : views_.airports()) {
        for (const auto& v : at.views) {
            const double d = groundDistanceM(camera, v.view.camera());
            if (d > nearestM || (nearest && d == nearestM)) continue;
            nearestM = d;
            nearest = protocol::BrowserView{at.icao.value(), v.name.value()};
        }
    }
    return nearest;
}

std::vector<std::string> Controller::browserClosed() {
    if (!browserAlive_) return {};
    browserAlive_ = false;
    browserBroken_ = false;
    browserSelected_.reset();
    browserAnswer_.reset();
    browserSent_.reset();
    const auto dropped = dropTargetOf(session::Source::Browser);
    if (!dropped) return {};
    return {"Browser extension disconnected: no longer following " + *dropped};
}

std::optional<std::string> Controller::browserReason() const {
    if (!browserSelected_) return "no aircraft is selected";
    const auto callsign = rig::Callsign::parse(*browserSelected_);
    if (!callsign) return *browserSelected_ + " isn't a callsign";
    const std::string& cs = callsign->value();
    const auto& sel = session_.selection();
    if (!sel || !sel->target) return "Spyglass was told to follow nothing: select " + cs + " again";
    if (sel->target->callsign != *callsign)
        return "Spyglass was told to follow " + sel->target->callsign.value() + " instead";
    if (sel->target->outOfRange) return cs + " is beyond " + rangeText();
    if (!alive()) return linkName(active_) + " isn't connected";
    if (!held(ownership_)) return "Spyglass isn't holding the camera: acquire it first";
    if (!lastTarget_ || lastTarget_->callsign != cs) return simName(active_) + " hasn't found " + cs + " yet";
    if (lastTarget_->state == protocol::TargetState::NOT_FOUND) return cs + " isn't in " + simName(active_);
    if (lastTarget_->state == protocol::TargetState::BAD_POSITION)
        return cs + " has no usable position in " + simName(active_);
    return std::nullopt;
}

std::optional<protocol::BrowserStatus> Controller::browserStatus(Clock::time_point now) {
    if (!browserAlive_) return std::nullopt;
    if (browserSent_ && now - browserCheckedAt_ < kBrowserStatusEvery) return std::nullopt;
    browserCheckedAt_ = now;
    if (browserAnswer_ && now - browserAnsweredAt_ > kBrowserAnswerFor) browserAnswer_.reset();
    const auto here = airport(std::nullopt);
    const auto reason = browserReason();
    protocol::BrowserStatus next{.airport = here ? std::optional(here->value()) : std::nullopt,
                                 .answer = browserAnswer_,
                                 .at = viewHeld(),
                                 .autoZoom = toBrowser(autoZoom_),
                                 .camera = held(ownership_) ? protocol::BrowserCamera::HELD
                                           : holding()      ? protocol::BrowserCamera::ASKING
                                                            : protocol::BrowserCamera::FREE,
                                 .cameraAt = browserCamera(),
                                 .label = toBrowser(label_),
                                 .labelNote = labelNote_,
                                 .reason = reason,
                                 .seq = browserSent_ ? browserSent_->seq : 0,
                                 .tracking = reason ? std::nullopt : browserSelected_,
                                 .type = protocol::BrowserStatusType::BROWSER_STATUS,
                                 .v = protocol::schema::kLinkVersion,
                                 .views = browserViews()};
    if (browserSent_ && now - browserSentAt_ < kBrowserStatusResend && sameStatus(next, *browserSent_))
        return std::nullopt;
    if (browserSent_) ++next.seq;
    browserSentAt_ = now;
    browserSent_ = std::move(next);
    return browserSent_;
}

void Controller::tellEuroScope(const std::vector<std::string>& lines) {
    for (auto& [plugin, es] : euroScopes_)
        if (es.alive) es.lines.insert(es.lines.end(), lines.begin(), lines.end());
}

std::vector<EsPlugin> Controller::euroScopes() const {
    std::vector<EsPlugin> heard;
    for (const auto& [plugin, es] : euroScopes_)
        if (es.alive) heard.push_back(plugin);
    return heard;
}

std::optional<protocol::EsStatus> Controller::esStatus(Clock::time_point now, EsPlugin to) {
    const auto found = euroScopes_.find(to);
    if (found == euroScopes_.end() || !found->second.alive) return std::nullopt;
    EuroScope& es = found->second;
    protocol::EsStatus next = es.sent.value_or(protocol::EsStatus{.answeredId = 0,
                                                                  .camera = std::nullopt,
                                                                  .following = std::nullopt,
                                                                  .lines = {},
                                                                  .messageId = messageId_,
                                                                  .seq = 0,
                                                                  .type = protocol::EsStatusType::ES_STATUS,
                                                                  .v = protocol::schema::kLinkVersion,
                                                                  .views = std::nullopt});
    const bool newLines = !es.lines.empty();
    if (newLines) {
        const auto n = std::min(es.lines.size(), kEsMaxLines);
        next.lines.assign(es.lines.begin(), es.lines.begin() + static_cast<std::ptrdiff_t>(n));
        es.lines.erase(es.lines.begin(), es.lines.begin() + static_cast<std::ptrdiff_t>(n));
        next.messageId = ++messageId_;
    }
    const auto followed = session_.followed();
    next.answeredId = es.answeredId;
    next.following = followed ? std::optional(followed->value()) : std::nullopt;
    next.camera = esCamera();
    next.views = esViews();
    const bool changed = !es.sent || next.answeredId != es.sent->answeredId ||
                         next.following != es.sent->following || !sameCamera(next.camera, es.sent->camera) ||
                         !sameViews(next.views, es.sent->views);
    const auto since = now - es.sentAt;
    const bool due = !es.sent || newLines || (changed && since >= kEsStatusEvery) || since >= kEsStatusResend;
    if (!due) return std::nullopt;
    next.seq = es.sent ? es.sent->seq + 1 : 0;
    es.sent = next;
    es.sentAt = now;
    return next;
}

std::optional<protocol::EsCamera> Controller::esCamera() const {
    if (!held(ownership_) || !session_.view()) return std::nullopt;
    const auto& v = *session_.view();
    return protocol::EsCamera{v.aim().headingDeg, v.camera().latDeg, v.camera().lonDeg};
}

std::optional<std::vector<protocol::EsSavedView>> Controller::esViews() const {
    const auto at = cameraPoint();
    if (!at) return std::nullopt;
    const std::optional<rig::GeoPoint> heldAt =
        held(ownership_) && session_.view() ? std::optional(session_.view()->camera()) : std::nullopt;
    std::vector<std::pair<double, protocol::EsSavedView>> near;
    for (const auto& airport : views_.airports()) {
        for (const auto& v : airport.views) {
            const double d = groundDistanceM(*at, v.view.camera());
            if (d > kEsViewsWithinM) continue;
            const bool active = heldAt && groundDistanceM(*heldAt, v.view.camera()) <= kAtViewM;
            near.emplace_back(
                d, protocol::EsSavedView{active, v.view.aim().headingDeg, airport.icao.value(),
                                         v.view.camera().latDeg, v.view.camera().lonDeg, v.name.value()});
        }
    }
    if (near.empty()) return std::nullopt;
    std::stable_sort(near.begin(), near.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<protocol::EsSavedView> out;
    for (const auto& [d, v] : near) {
        if (out.size() == kEsMaxViews) break;
        out.push_back(v);
    }
    return out;
}

std::vector<std::string> Controller::ticked(Clock::time_point now) {
    std::vector<std::string> out;
    apply(own::Tick{now}, out);
    for (const Sim s : {Sim::Msfs, Sim::XPlane}) {
        Heard& h = heard(s);
        if (!h.alive || !h.at || now - *h.at <= kPluginSilence) continue;
        h.alive = false;
        if (s == active_) gone(out);
    }
    if (pending_ && now > pending_->deadline) {
        out.push_back(pending_->what == Awaiting::Acquire
                          ? simName(active_) + " didn't hand over the camera: still asking"
                          : simName(active_) + " didn't confirm the change");
        pending_.reset();
    }
    return out;
}

std::vector<std::string> Controller::load(const protocol::SavedViews& saved) {
    auto [airports, unusable] = fromWire(saved);
    views_ = session::SavedViews(std::move(airports));
    cinematic_ = saved.cinematic.value_or(true);
    panDegPerSecond_ = saved.panDegPerSecond.value_or(rig::kPanDegPerSecond);
    range_ = session::Range::nauticalMiles(saved.rangeNm.value_or(session::kStandardRangeNm))
                 .value_or(session::Range::standard());
    session_.setRange(range_);
    voices_.setStay(saved.voiceStaySeconds.value_or(session::kVoiceStaySeconds));
    refresh();
    std::vector<std::string> out;
    if (unusable)
        out.push_back(format("[APP-VIEWS-LOAD] %zu saved view%s can't be used: %s dropped", unusable,
                             unusable == 1 ? "" : "s", unusable == 1 ? "it is" : "they are"));
    std::size_t count = 0;
    for (const auto& a : views_.airports()) count += a.views.size();
    if (count)
        out.push_back(format("%zu saved view%s at %zu airport%s: position list shows them", count,
                             count == 1 ? "" : "s", views_.airports().size(),
                             views_.airports().size() == 1 ? "" : "s"));
    return out;
}

std::vector<std::string> Controller::importViews(const protocol::SavedViews& shared) {
    auto [airports, unusable] = fromWire(shared);
    std::vector<std::string> out;
    std::size_t added = 0, renamed = 0, already = 0, full = 0, airportsAdded = 0;
    std::optional<session::Icao> last;
    for (auto& airport : airports) {
        unusable += std::erase_if(airport.views, [](const auto& v) { return !plausible(v.view); });
        const session::Merged merged = views_.merge(airport);
        added += merged.added.size();
        renamed += merged.renamed;
        already += merged.already;
        full += merged.full;
        if (merged.added.empty()) continue;
        last = airport.icao;
        if (++airportsAdded > kImportMaxLines) continue;
        std::string names;
        for (const auto& name : merged.added) names += (names.empty() ? "" : ", ") + name.value();
        out.push_back(airport.icao.value() + ": " + names);
    }
    if (airportsAdded > kImportMaxLines)
        out.push_back(format("and %zu more", airportsAdded - kImportMaxLines));
    const auto views = [](std::size_t n) { return format("%zu view%s", n, n == 1 ? "" : "s"); };
    if (added) {
        viewsChanged_ = true;
        if (airportsAdded == 1) lastAirport_ = last;
        out.insert(out.begin(), "imported " + views(added) + ":");
    }
    if (renamed) out.push_back(views(renamed) + " got a number, as you have others with those names");
    if (already) out.push_back(views(already) + " you already had");
    if (unusable) out.push_back(views(unusable) + " left out: not a place a camera can be");
    if (full)
        out.push_back(views(full) + format(" left out: at most %zu airports, and %zu views at each",
                                           session::kMaxAirports, session::kMaxViewsPerAirport));
    if (out.empty()) out.push_back("there are no views in that file");
    if (added) out.push_back("position load <ICAO> <view> goes to one");
    return out;
}

std::variant<protocol::SavedViews, std::string> Controller::viewsToShare(
    const console::ExportViews& wanted) const {
    protocol::SavedViews out;
    if (wanted.all) {
        for (const auto& a : views_.airports()) out.airports.push_back(toWire(a));
        if (out.airports.empty()) return "no views saved to export: position save <ICAO> <view> saves one";
        return out;
    }
    const auto icao = airport(wanted.icao);
    if (!icao) return "no airport in context: type position export <ICAO>, or position export all";
    const session::AirportViews* at = views_.at(*icao);
    if (!at) return "no views saved at " + icao->value();
    out.airports.push_back(toWire(*at));
    return out;
}

std::optional<protocol::SavedViews> Controller::viewsToSave() const {
    if (!viewsChanged_) return std::nullopt;
    protocol::SavedViews out;
    out.cinematic = cinematic_;
    out.panDegPerSecond = panDegPerSecond_;
    out.rangeNm = range_.nm();
    out.voiceStaySeconds = voices_.staySeconds();
    for (const auto& a : views_.airports()) out.airports.push_back(toWire(a));
    return out;
}

void Controller::gone(std::vector<std::string>& out) {
    const bool wasHolding = holding();
    apply(own::SimDisconnected{}, out);
    out.push_back(linkName(active_) +
                  (wasHolding ? " stopped answering: camera lost" : " stopped answering"));
    // MSFS, if it is the one that went quiet, is no longer alive, so says nothing here.
    simView_.reset();
    gaze_.reset();
    active_ = idleSim_;
    if (heard(Sim::Msfs).alive) out.emplace_back("using MSFS");
}

std::optional<protocol::Intent> Controller::outgoing(Clock::time_point now) {
    if (sentSeq_ == intent_.seq && now - sentAt_ < kIntentResend) return std::nullopt;
    sentSeq_ = intent_.seq;
    sentAt_ = now;
    return intent_;
}

void Controller::apply(const own::Event& event, std::vector<std::string>& out) {
    const own::State before = ownership_;
    ownership_ = own::next(before, event).state;
    if (ownership_ == before) return;

    if (std::holds_alternative<own::Tracking>(ownership_) && std::holds_alternative<own::Acquiring>(before)) {
        // ADR 0007 rule 4: until a position is given, the camera stays where the sim's view was.
        if (!session_.view() && simView_) {
            if (const auto view = fromWire(*simView_)) session_.moveTo(*view);
        }
        out.push_back("camera held at " +
                      (session_.view() ? viewText(*session_.view()) : simName(active_) + "'s view"));
        if (pending_ && pending_->what == Awaiting::Acquire) pending_.reset();
    }
    if (const auto* lost = std::get_if<own::Lost>(&ownership_)) {
        pending_.reset();
        session_.forgetView();
        // A disconnect is told by tick(), with the plugin.
        if (lost->reason != own::LossReason::SimDisconnected)
            out.push_back("camera lost: " + lossText(lost->reason, active_) +
                          ". Type acquire to take it back");
    }
    refresh();
}

void Controller::confirm(const sim::Report& state, std::vector<std::string>& out) {
    if (!pending_ || pending_->what == Awaiting::Acquire) return;
    if (!state.appliedSeq || *state.appliedSeq < pending_->seq) return;
    switch (pending_->what) {
        case Awaiting::Release:
            out.emplace_back("camera released");
            break;
        case Awaiting::Move:
            out.push_back("camera moved to " + viewText(*session_.view()));
            break;
        case Awaiting::Clear:
            out.emplace_back("no target: the camera rests at its view");
            break;
        case Awaiting::AutoZoom:
            out.push_back(autoZoomText(autoZoom_));
            break;
        case Awaiting::Cinematic:
            out.push_back(cinematicText(cinematic_, panDegPerSecond_));
            break;
        case Awaiting::Track: {
            const auto followed = session_.followed();
            if (!state.target || !followed || state.target->callsign != followed->value()) return;
            out.push_back(targetLine(*state.target, active_));
            lastTarget_ = state.target;
            break;
        }
        case Awaiting::Acquire:
            return;
    }
    pending_.reset();
}

void Controller::checkRange(const sim::Report& state, Clock::time_point now, std::vector<std::string>& out) {
    if (!state.target || !state.target->rangeM) return;
    const auto callsign = rig::Callsign::parse(state.target->callsign);
    if (!callsign) return;
    const bool wasFollowed = session_.followed() == *callsign;
    session_.targetRange(*callsign, *state.target->rangeM, now);
    if (wasFollowed && !session_.followed()) {
        out.push_back(callsign->value() + " is beyond " + rangeText() +
                      " and moving away: back to the camera's view");
        lastTarget_.reset();
        refresh();
    }
}

void Controller::noticeTargetChange(const sim::Report& state, std::vector<std::string>& out) {
    const auto followed = session_.followed();
    if (!followed || !state.target || state.target->callsign != followed->value()) return;
    // The voice moves all the time, so EuroScope isn't told of each aircraft it finds.
    const bool quiet = session_.selection()->source == session::Source::Voice &&
                       state.target->state == protocol::TargetState::TRACKING;
    if (!quiet && (!lastTarget_ || lastTarget_->state != state.target->state))
        out.push_back(targetNotice(*state.target, active_));
    lastTarget_ = state.target;
}

protocol::Intent Controller::intentFor(sim::Sim sim, protocol::Intent intent) const {
    if (sim == active_) return intent;
    intent.hold = false;
    intent.target.reset();
    return intent;
}

sim::Report fromXplane(const protocol::XplaneState& state) {
    sim::Report r;
    r.acquireId = state.acquireId;
    r.appliedSeq = state.appliedSeq;
    switch (state.camera) {
        case protocol::CameraHold::HELD:
            r.camera = sim::Camera::Acquired;
            break;
        case protocol::CameraHold::FREE:
            r.camera = sim::Camera::NotAcquired;
            break;
        case protocol::CameraHold::LOST:
            r.camera = sim::Camera::ViewChanged;
            break;
    }
    r.view = state.view;
    if (state.gaze) r.gaze = sim::Gaze{state.gaze->headingDeg, state.gaze->widthDeg};
    r.target = state.target;
    r.keys = state.keys;
    if (state.others)
        for (const protocol::OtherAircraft& a : state.others->aircraft)
            r.neighbours.push_back({.callsign = a.callsign,
                                    .airframe = {a.aircraftType, a.spanM},
                                    .altM = a.altM,
                                    .rangeM = a.rangeM,
                                    .seenAt = {a.rightShare, a.upShare},
                                    .zoom = state.others->zoom});
    return r;
}

bool Controller::holding() const {
    return std::holds_alternative<own::Acquiring>(ownership_) || held(ownership_);
}

std::string Controller::rangeText() const { return typed(range_.nm()) + " NM"; }

void Controller::refresh() {
    protocol::Intent next = intent_;
    next.hold = holding();
    next.acquireId = acquireId_;
    next.autoZoom = share();
    next.cutToTarget = !cinematic_;
    next.panDegPerSecond = panDegPerSecond_;
    next.nudge = nudge();
    next.view = session_.view() ? std::optional(toWire(*session_.view())) : std::nullopt;
    const auto followed = session_.followed();
    next.target = followed ? std::optional(followed->value()) : std::nullopt;
    next.others = othersWanted(label_);
    next.nearbyNm = nearbyNm();
    if (sameContent(next, intent_)) return;
    next.seq = intent_.seq + 1;
    intent_ = std::move(next);
}

void Controller::await(Awaiting what, Clock::time_point now) {
    pending_ = Pending{what, intent_.seq, now + kConfirmWait};
}

}  // namespace spyglass::app
