#include "spyglass/euroscope/plugin_core.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

#include "spyglass/console/parse.h"
#include "spyglass/protocol/schemas.h"
#include "spyglass/rig/callsign.h"
#include "spyglass/rig/geo.h"
#include "spyglass/rig/icao.h"

namespace spyglass::euroscope {

namespace {

constexpr std::string_view kCommand = ".spyglass";

bool startsWithCommand(std::string_view line) {
    if (line.size() < kCommand.size()) return false;
    for (std::size_t i = 0; i < kCommand.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(line[i])) != kCommand[i]) return false;
    return line.size() == kCommand.size() || std::isspace(static_cast<unsigned char>(line[kCommand.size()]));
}

protocol::EsAutoZoom settingFor(console::AutoZoomMode mode) {
    switch (mode) {
        case console::AutoZoomMode::Off:
            return protocol::EsAutoZoom::OFF;
        case console::AutoZoomMode::Wide:
            return protocol::EsAutoZoom::ON;
        case console::AutoZoomMode::Spotter:
            return protocol::EsAutoZoom::SPOTTER;
    }
    throw std::invalid_argument("[ESP-AUTOZOOM] unknown auto-zoom mode");
}

protocol::EsLabel settingFor(console::LabelMode mode) {
    switch (mode) {
        case console::LabelMode::Off:
            return protocol::EsLabel::OFF;
        case console::LabelMode::On:
            return protocol::EsLabel::ON;
        case console::LabelMode::Active:
            return protocol::EsLabel::ACTIVE;
        case console::LabelMode::All:
            return protocol::EsLabel::ALL;
    }
    throw std::invalid_argument("[ESP-LABEL] unknown label mode");
}

protocol::EsLabel settingFor(console::LabelLook look) {
    switch (look) {
        case console::LabelLook::Auto:
            return protocol::EsLabel::AUTO;
        case console::LabelLook::Day:
            return protocol::EsLabel::DAY;
        case console::LabelLook::Night:
            return protocol::EsLabel::NIGHT;
    }
    throw std::invalid_argument("[ESP-LABEL-LOOK] unknown label look");
}

protocol::EsLabel settingFor(console::LabelStyle style) {
    switch (style) {
        case console::LabelStyle::Card:
            return protocol::EsLabel::CARD;
        case console::LabelStyle::Radar:
            return protocol::EsLabel::RADAR;
    }
    throw std::invalid_argument("[ESP-LABEL-STYLE] unknown label style");
}

// A wake turbulence category, or nothing for what isn't one.
std::optional<std::string> wakeOf(const std::string& text) {
    if (text == "L" || text == "M" || text == "H" || text == "J") return text;
    return std::nullopt;
}

protocol::EsCommand ask(protocol::EsRequestKind kind) {
    return {.altM = std::nullopt,
            .autoZoom = std::nullopt,
            .callsign = std::nullopt,
            .cinematic = std::nullopt,
            .icao = std::nullopt,
            .kind = kind,
            .label = std::nullopt,
            .latDeg = std::nullopt,
            .lonDeg = std::nullopt,
            .newName = std::nullopt,
            .panDegPerSecond = std::nullopt,
            .rangeNm = std::nullopt,
            .ui = std::nullopt,
            .view = std::nullopt,
            .voice = std::nullopt,
            .voiceStaySeconds = std::nullopt};
}

protocol::EsCommand askAt(protocol::EsRequestKind kind, const std::optional<session::Icao>& icao) {
    auto r = ask(kind);
    if (icao) r.icao = icao->value();
    return r;
}

protocol::EsCommand askFor(protocol::EsRequestKind kind, const console::ViewRef& ref) {
    auto r = askAt(kind, ref.icao);
    r.view = ref.name.value();
    return r;
}

protocol::EsCommand trackRequest(const rig::Callsign& callsign) {
    auto r = ask(protocol::EsRequestKind::TRACK);
    r.callsign = callsign.value();
    return r;
}

// The request a console command makes from EuroScope (ADR 0013 rule 2): every command but help, radar
// and click, which the plugin answers itself, and quit, phone, position undo, position import and position
// export, which EuroScope doesn't take.
protocol::EsCommand requestFor(const console::Command& command) {
    using protocol::EsRequestKind;
    if (const auto* a = std::get_if<console::Acquire>(&command))
        return a->view ? askFor(EsRequestKind::ACQUIRE, *a->view) : ask(EsRequestKind::ACQUIRE);
    if (const auto* v = std::get_if<console::SaveView>(&command))
        return askFor(EsRequestKind::POSITION_SAVE, v->ref);
    if (const auto* v = std::get_if<console::LoadView>(&command))
        return askFor(EsRequestKind::POSITION_LOAD, v->ref);
    if (const auto* v = std::get_if<console::DefaultView>(&command))
        return askFor(EsRequestKind::POSITION_DEFAULT, v->ref);
    if (const auto* v = std::get_if<console::RenameView>(&command)) {
        auto r = askFor(EsRequestKind::POSITION_RENAME, v->ref);
        r.newName = v->newName.value();
        return r;
    }
    if (const auto* v = std::get_if<console::DeleteView>(&command))
        return askFor(EsRequestKind::POSITION_DELETE, v->ref);
    if (const auto* v = std::get_if<console::ListViews>(&command))
        return askAt(EsRequestKind::POSITION_LIST, v->icao);
    if (std::holds_alternative<console::Release>(command)) return ask(EsRequestKind::RELEASE);
    if (std::holds_alternative<console::ClearTarget>(command)) return ask(EsRequestKind::NONE);
    if (std::holds_alternative<console::Reset>(command)) return ask(EsRequestKind::RESET);
    if (std::holds_alternative<console::Status>(command)) return ask(EsRequestKind::STATUS);
    if (const auto* t = std::get_if<console::Track>(&command)) return trackRequest(t->callsign);
    if (const auto* u = std::get_if<console::Ui>(&command)) {
        auto r = ask(EsRequestKind::UI);
        r.ui = u->on;
        return r;
    }
    if (const auto* s = std::get_if<console::SetRange>(&command)) {
        auto r = ask(EsRequestKind::RANGE);
        r.rangeNm = s->range.nm();
        return r;
    }
    if (const auto* z = std::get_if<console::AutoZoom>(&command)) {
        auto r = ask(EsRequestKind::AUTOZOOM);
        r.autoZoom = settingFor(z->mode);
        return r;
    }
    if (const auto* c = std::get_if<console::Cinematic>(&command)) {
        auto r = ask(EsRequestKind::CINEMATIC);
        r.cinematic = c->on;
        r.panDegPerSecond = c->panDegPerSecond;
        return r;
    }
    if (const auto* v = std::get_if<console::Voice>(&command)) {
        auto r = ask(EsRequestKind::VOICE);
        r.voice = v->on;
        r.voiceStaySeconds = v->staySeconds;
        return r;
    }
    if (const auto* l = std::get_if<console::Label>(&command)) {
        auto r = ask(EsRequestKind::LABEL);
        r.label = settingFor(l->mode);
        return r;
    }
    if (const auto* l = std::get_if<console::SetLabelLook>(&command)) {
        auto r = ask(EsRequestKind::LABEL);
        r.label = settingFor(l->look);
        return r;
    }
    if (const auto* l = std::get_if<console::SetLabelStyle>(&command)) {
        auto r = ask(EsRequestKind::LABEL);
        r.label = settingFor(l->style);
        return r;
    }
    if (const auto* p = std::get_if<console::Position>(&command)) {
        auto r = ask(EsRequestKind::POSITION);
        r.latDeg = p->latDeg;
        r.lonDeg = p->lonDeg;
        r.altM = p->altM;
        return r;
    }
    throw std::invalid_argument("[ESP-REQUEST] this command makes no request");
}

bool same(const std::optional<protocol::EsFlight>& a, const std::optional<protocol::EsFlight>& b) {
    if (!a || !b) return a.has_value() == b.has_value();
    return a->callsign == b->callsign && a->origin == b->origin && a->destination == b->destination &&
           a->aircraftType == b->aircraftType && a->wake == b->wake;
}

std::vector<std::string> helpLines(console::ClickKey key) {
    std::vector<std::string> lines{helpIntro(key)};
    std::istringstream help(console::helpText(console::Front::EuroScope));
    for (std::string line; std::getline(help, line);) lines.push_back(line);
    return lines;
}

}  // namespace

std::string usage(console::ClickKey key) {
    return "Spyglass: .spyglass help lists the commands; or " + console::nameOf(key) +
           "+click an aircraft to follow it, and again to stop";
}

std::string radarOff(console::ClickKey key) {
    return "radar off: the camera and saved views aren't drawn on the radar screen; " + console::nameOf(key) +
           "+click an aircraft still follows it";
}

std::string clickKeySet(console::ClickKey key) {
    const std::string name = console::nameOf(key);
    return "click " + name + ": " + name + "+click an aircraft to follow it, and again to stop";
}

std::string helpIntro(console::ClickKey key) {
    return "Spyglass: type .spyglass and one of these (in the Spyglass tab, the command alone), or " +
           console::nameOf(key) + "+click an aircraft to follow it";
}

PluginCore::PluginCore(std::int64_t loadMs, bool drawsOnRadar, console::ClickKey clickKey,
                       std::optional<std::int64_t> processId)
    : requestId_(loadMs), processId_(processId), drawsOnRadar_(drawsOnRadar), clickKey_(clickKey) {}

std::optional<std::vector<std::string>> PluginCore::command(std::string_view line, Clock::time_point now) {
    if (!startsWithCommand(line)) return std::nullopt;
    return run(line.substr(kCommand.size()), now);
}

std::vector<std::string> PluginCore::typedInTab(std::string_view line, Clock::time_point now) {
    return run(startsWithCommand(line) ? line.substr(kCommand.size()) : line, now);
}

std::vector<std::string> PluginCore::run(std::string_view line, Clock::time_point now) {
    const auto parsed = console::parse(line);
    if (const auto* usage = std::get_if<console::Usage>(&parsed)) return {"Spyglass: " + usage->message};
    const auto* command = std::get_if<console::Command>(&parsed);
    if (!command) return {usage(clickKey_)};
    if (std::holds_alternative<console::Help>(*command)) return helpLines(clickKey_);
    if (std::holds_alternative<console::Quit>(*command)) return {kQuitInConsole};
    if (std::holds_alternative<console::UndeleteView>(*command)) return {kUndoInSpyglass};
    if (std::holds_alternative<console::ImportViews>(*command) ||
        std::holds_alternative<console::ExportViews>(*command))
        return {kShareInConsole};
    if (std::holds_alternative<console::Phone>(*command)) return {kPhoneInSpyglass};
    if (const auto* radar = std::get_if<console::Radar>(command)) {
        drawsOnRadar_ = radar->on;
        return {radar->on ? kRadarOn : radarOff(clickKey_)};
    }
    if (const auto* click = std::get_if<console::SetClickKey>(command)) {
        clickKey_ = click->key;
        return {clickKeySet(clickKey_)};
    }
    request(requestFor(*command));
    if (!appHeard(now)) return {"Spyglass isn't running: the request waits until it is"};
    return {};
}

void PluginCore::leftPressed(bool keyHeld) {
    if (keyHeld)
        click_ = Click{.released = false,
                       .selectedBefore = selected_,
                       .loadView = std::nullopt,
                       .aircraft = std::nullopt};
    else
        click_.reset();
}

void PluginCore::leftReleased() {
    if (click_) click_->released = true;
}

void PluginCore::clickedOnView(std::string_view icao, std::string_view name) {
    if (!click_) return;
    auto load = ask(protocol::EsRequestKind::POSITION_LOAD);
    load.icao = std::string(icao);
    load.view = std::string(name);
    click_->loadView = std::move(load);
}

void PluginCore::clickedOnAircraft(std::string callsign) {
    if (click_) click_->aircraft = std::move(callsign);
}

std::vector<std::string> PluginCore::selected(const std::optional<std::string>& callsign) {
    selected_ = callsign;
    if (!click_ || !click_->released) return {};
    const Click click = *std::exchange(click_, std::nullopt);
    return ctrlClicked(click, callsign);
}

std::vector<std::string> PluginCore::ctrlClicked(const Click& click,
                                                 const std::optional<std::string>& callsign) {
    if (click.loadView && callsign == click.selectedBefore) {
        request(*click.loadView);
        return {};
    }
    const std::optional<std::string> clicked = click.aircraft ? click.aircraft : callsign;
    if (!clicked) return {"Spyglass: no aircraft selected to follow"};
    const auto parsed = rig::Callsign::parse(*clicked);
    if (!parsed) return {"[ESP-CALLSIGN] Spyglass can't follow \"" + *clicked + "\": not a callsign"};
    const auto followed = following_ ? rig::Callsign::parse(*following_) : std::nullopt;
    if (followed == parsed)
        request(ask(protocol::EsRequestKind::NONE));
    else
        request(trackRequest(*parsed));
    return {};
}

std::vector<std::string> PluginCore::received(const protocol::EsStatus& status, Clock::time_point now) {
    std::vector<std::string> out;
    if (!connected_) out.emplace_back("connected to Spyglass");
    connected_ = true;
    appHeardAt_ = now;
    following_ = status.following;
    camera_ = status.camera;
    views_ = status.views.value_or(std::vector<protocol::EsSavedView>{});
    if (status.answeredId == requestId_) pending_.reset();
    const bool first = !messageId_.has_value();
    const bool fresh = messageId_ != status.messageId;
    messageId_ = status.messageId;
    if (!first && fresh) out.insert(out.end(), status.lines.begin(), status.lines.end());
    return out;
}

std::vector<ViewMark> PluginCore::viewMarks(Clock::time_point now) const {
    if (!drawsOnRadar_ || !appHeard(now)) return {};
    const bool oneAirport = std::all_of(views_.begin(), views_.end(), [&](const protocol::EsSavedView& v) {
        return v.icao == views_.front().icao;
    });
    std::vector<ViewMark> out;
    for (const auto& v : views_) {
        const rig::GeoPoint ahead = rig::shifted({v.latDeg, v.lonDeg, 0}, v.headingDeg, kAheadM, 0);
        out.push_back({v.latDeg, v.lonDeg, ahead.latDeg, ahead.lonDeg, v.icao, v.name,
                       oneAirport ? v.name : v.icao + " " + v.name, v.active});
    }
    return out;
}

std::optional<CameraMark> PluginCore::cameraMark(Clock::time_point now) const {
    if (!drawsOnRadar_ || !camera_ || !appHeard(now)) return std::nullopt;
    const rig::GeoPoint ahead =
        rig::shifted({camera_->latDeg, camera_->lonDeg, 0}, camera_->headingDeg, kAheadM, 0);
    return CameraMark{camera_->latDeg, camera_->lonDeg, ahead.latDeg, ahead.lonDeg, following_};
}

void PluginCore::flightPlan(const std::optional<FlightPlan>& plan) {
    std::optional<protocol::EsFlight> next;
    if (plan && following_)
        next = protocol::EsFlight{.aircraftType = rig::icaoCode(plan->aircraftType),
                                  .callsign = *following_,
                                  .destination = rig::icaoCode(plan->destination),
                                  .origin = rig::icaoCode(plan->origin),
                                  .wake = wakeOf(plan->wake)};
    if (same(next, flight_)) return;
    flight_ = std::move(next);
    sendNow_ = true;
}

void PluginCore::rdfLoaded(bool loaded) {
    if (loaded == transmitting_.has_value()) return;
    transmitting_.reset();
    if (loaded) transmitting_.emplace();
    sendNow_ = true;
}

void PluginCore::transmitting(std::string_view callsigns) {
    std::vector<std::string> next;
    while (!callsigns.empty() && next.size() < kMostTransmitting) {
        const auto end = callsigns.find(':');
        // Controllers and ATIS have an underscore (EGLL_TWR), which no aircraft's callsign may.
        const auto aircraft = rig::Callsign::parse(callsigns.substr(0, end));
        callsigns = end == std::string_view::npos ? std::string_view{} : callsigns.substr(end + 1);
        if (aircraft && aircraft->value().size() <= kLongestCallsign &&
            std::ranges::find(next, aircraft->value()) == next.end())
            next.push_back(aircraft->value());
    }
    if (transmitting_ == next) return;
    transmitting_ = std::move(next);
    sendNow_ = true;
}

std::optional<Clock::duration> StallWatch::tick(Clock::time_point now) {
    const std::optional<Clock::time_point> last = std::exchange(last_, now);
    if (!last || now - *last <= kStallAfter) return std::nullopt;
    return now - *last;
}

std::vector<std::string> PluginCore::tick(Clock::time_point now) {
    if (!connected_ || appHeard(now)) return {};
    connected_ = false;
    return {"Spyglass stopped answering"};
}

bool PluginCore::startApp(Clock::time_point now) {
    if (!firstLookAt_) firstLookAt_ = now;
    if (startAsked_ || appHeardAt_ || now - *firstLookAt_ < kStartAppAfter) return false;
    startAsked_ = true;
    return true;
}

std::optional<protocol::EsRequest> PluginCore::outgoing(Clock::time_point now) {
    if (!sendNow_ && sentAt_ && now - *sentAt_ < kRequestResend) return std::nullopt;
    sendNow_ = false;
    sentAt_ = now;
    return protocol::EsRequest{.flight = flight_,
                               .processId = processId_,
                               .request = pending_,
                               .requestId = requestId_,
                               .seq = seq_++,
                               .transmitting = transmitting_,
                               .type = protocol::EsRequestType::ES_REQUEST,
                               .v = protocol::schema::kLinkVersion};
}

void PluginCore::request(protocol::EsCommand command) {
    ++requestId_;
    pending_ = std::move(command);
    sendNow_ = true;
}

bool PluginCore::appHeard(Clock::time_point now) const {
    return appHeardAt_ && now - *appHeardAt_ <= kAppSilence;
}

}  // namespace spyglass::euroscope
