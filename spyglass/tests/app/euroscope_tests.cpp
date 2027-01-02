// The app's side of the EuroScope plugin link: requests by id in, answers and status out (ADR 0013).
#include <doctest/doctest.h>

#include "../support/app_fixtures.h"
#include "spyglass/app/controller.h"
#include "spyglass/link/link.h"

using namespace spyglass;
using namespace spyglass::testing;
using app::Clock;
using app::Controller;

namespace {

constexpr std::int64_t kFirstId = 1765900000001;

protocol::EsRequest esRequest(std::int64_t id, std::optional<protocol::EsCommand> request) {
    return {.request = std::move(request),
            .requestId = id,
            .seq = 0,
            .type = protocol::EsRequestType::ES_REQUEST,
            .v = 2};
}

protocol::EsRequest esTrack(std::int64_t id, const char* callsign) {
    return esRequest(id, protocol::EsCommand{.callsign = callsign, .kind = protocol::EsRequestKind::TRACK});
}

protocol::EsRequest esAsk(std::int64_t id, protocol::EsRequestKind kind) {
    return esRequest(id, protocol::EsCommand{.callsign = std::nullopt, .kind = kind});
}

protocol::EsRequest esAutoZoom(std::int64_t id, std::optional<protocol::EsAutoZoom> setting) {
    return esRequest(id, protocol::EsCommand{.autoZoom = setting, .kind = protocol::EsRequestKind::AUTOZOOM});
}

protocol::EsRequest esPosition(std::int64_t id, std::optional<double> latDeg, std::optional<double> lonDeg,
                               std::optional<double> altM) {
    return esRequest(
        id, protocol::EsCommand{
                .altM = altM, .kind = protocol::EsRequestKind::POSITION, .latDeg = latDeg, .lonDeg = lonDeg});
}

protocol::EsRequest esView(std::int64_t id, protocol::EsRequestKind kind, std::optional<std::string> icao,
                           std::optional<std::string> view) {
    return esRequest(id, protocol::EsCommand{.icao = std::move(icao), .kind = kind, .view = std::move(view)});
}

// The plugin's snapshot once its last request was answered.
protocol::EsRequest esQuiet(std::int64_t id) { return esRequest(id, std::nullopt); }

std::optional<std::string> sentTarget(Controller& c) { return c.outgoing(kT0).value().target; }

// `c` with the EuroScope plugin heard, and the lines that caused already sent to it.
void withPlugin(Controller& c, Clock::time_point now = kT0) {
    c.received(esQuiet(1), now);
    c.esStatus(now);
}

}  // namespace

// --- Requests

TEST_CASE("a track request from EuroScope follows the aircraft") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    CHECK(sentTarget(c) == "BAW31A");
}

TEST_CASE("a track request is shown in the console with its answer") {
    Controller c = connected();
    CHECK(c.received(esTrack(kFirstId, "BAW31A"), kT0) ==
          Lines{"EuroScope plugin connected", "EuroScope: track BAW31A",
                "will follow BAW31A once the camera is held"});
}

TEST_CASE("a request resent with the same id is carried out once") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    c.command(console::ClearTarget{}, kT0);
    c.received(esTrack(kFirstId, "BAW31A"), kT0 + 1s);
    CHECK_FALSE(sentTarget(c).has_value());
}

TEST_CASE("a request with a new id is carried out") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    c.received(esTrack(kFirstId + 1, "EZY41PR"), kT0);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("a lower id, from a reloaded plugin, is carried out") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    c.received(esTrack(kFirstId - 5000, "EZY41PR"), kT0);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("a snapshot without a request carries nothing out") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    c.command(console::ClearTarget{}, kT0);
    c.received(esQuiet(kFirstId), kT0 + 1s);
    CHECK_FALSE(sentTarget(c).has_value());
}

TEST_CASE("none from EuroScope stops following an aircraft the console chose") {
    Controller c = holding();
    c.received(esAsk(kFirstId, protocol::EsRequestKind::NONE), kT0);
    c.command(trackCmd("BAW31A"), kT0);
    c.received(esAsk(kFirstId + 1, protocol::EsRequestKind::NONE), kT0);
    CHECK_FALSE(sentTarget(c).has_value());
}

TEST_CASE("acquire from EuroScope asks for the camera") {
    Controller c = connected();
    c.received(esAsk(kFirstId, protocol::EsRequestKind::ACQUIRE), kT0);
    CHECK(c.outgoing(kT0).value().hold);
}

TEST_CASE("release from EuroScope gives the camera back") {
    Controller c = holding();
    c.received(esAsk(kFirstId, protocol::EsRequestKind::RELEASE), kT0);
    CHECK_FALSE(c.outgoing(kT0).value().hold);
}

TEST_CASE("a track request for something that isn't a callsign is refused") {
    Controller c = holding();
    CHECK(c.received(esTrack(kFirstId, "BAW*31"), kT0).back() ==
          "[APP-ES-CALLSIGN] EuroScope asked to track \"BAW*31\", which isn't a callsign");
}

TEST_CASE("autozoom from EuroScope sets auto-zoom") {
    Controller c = holding();
    c.received(esAutoZoom(kFirstId, protocol::EsAutoZoom::SPOTTER), kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kSpotterShare);
}

TEST_CASE("autozoom on from EuroScope zooms with room around the target") {
    Controller c = holding();
    c.received(esAutoZoom(kFirstId, protocol::EsAutoZoom::ON), kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kWideShare);
}

TEST_CASE("autozoom off from EuroScope stops auto-zoom") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    c.received(esAutoZoom(kFirstId, protocol::EsAutoZoom::OFF), kT0);
    CHECK_FALSE(c.outgoing(kT0)->autoZoom.has_value());
}

TEST_CASE("an autozoom request is shown in the console with its setting") {
    Controller c = holding();
    withPlugin(c);
    CHECK(c.received(esAutoZoom(kFirstId, protocol::EsAutoZoom::SPOTTER), kT0).front() ==
          "EuroScope: autozoom spotter");
}

TEST_CASE("an autozoom request without its setting is refused") {
    Controller c = holding();
    CHECK(c.received(esAutoZoom(kFirstId, std::nullopt), kT0).back() ==
          "[APP-ES-AUTOZOOM] EuroScope asked for auto-zoom without saying how");
}

TEST_CASE("position from EuroScope moves the camera") {
    Controller c = holding();
    c.received(esPosition(kFirstId, 53.361379, -2.271891, 132.6), kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(53.361379));
}

TEST_CASE("position from EuroScope moves the camera east or west") {
    Controller c = holding();
    c.received(esPosition(kFirstId, 53.361379, -2.271891, 132.6), kT0);
    CHECK(c.outgoing(kT0)->view->lonDeg == doctest::Approx(-2.271891));
}

TEST_CASE("position from EuroScope moves the camera to its altitude") {
    Controller c = holding();
    c.received(esPosition(kFirstId, 53.361379, -2.271891, 132.6), kT0);
    CHECK(c.outgoing(kT0)->view->altM == doctest::Approx(132.6));
}

TEST_CASE("position from EuroScope without an altitude keeps the current one") {
    Controller c = holding();
    c.received(esPosition(kFirstId, 53.361379, -2.271891, std::nullopt), kT0);
    CHECK(c.outgoing(kT0)->view->altM == doctest::Approx(106.1));
}

TEST_CASE("a position request is shown in the console with its place") {
    Controller c = holding();
    withPlugin(c);
    CHECK(c.received(esPosition(kFirstId, 53.361379, -2.271891, 132.6), kT0).front() ==
          "EuroScope: position 53.361379 -2.271891 132.6");
}

TEST_CASE("a position request without its altitude is shown without one") {
    Controller c = holding();
    withPlugin(c);
    CHECK(c.received(esPosition(kFirstId, 53.361379, -2.271891, std::nullopt), kT0).front() ==
          "EuroScope: position 53.361379 -2.271891");
}

TEST_CASE("a position request without a latitude is refused") {
    Controller c = holding();
    CHECK(c.received(esPosition(kFirstId, std::nullopt, -2.271891, 132.6), kT0).back() ==
          "[APP-ES-POSITION] EuroScope asked to move the camera without saying where");
}

TEST_CASE("a position request without a longitude is refused") {
    Controller c = holding();
    CHECK(c.received(esPosition(kFirstId, 53.361379, std::nullopt, 132.6), kT0).back() ==
          "[APP-ES-POSITION] EuroScope asked to move the camera without saying where");
}

TEST_CASE("reset from EuroScope centres the framing") {
    Controller c = holding();
    withPlugin(c);
    CHECK(c.received(esAsk(kFirstId, protocol::EsRequestKind::RESET), kT0) ==
          Lines{"EuroScope: reset", "framing already centred"});
}

TEST_CASE("cinematic from EuroScope is carried out") {
    Controller c = connected();
    CHECK(c.received(esRequest(kFirstId, protocol::EsCommand{.cinematic = false,
                                                             .kind = protocol::EsRequestKind::CINEMATIC}),
                     kT0)
              .back() == "cinematic off: the camera jumps straight to a new aircraft");
    CHECK(c.outgoing(kT0)->cutToTarget == true);
}

TEST_CASE("cinematic with a speed from EuroScope is carried out, and named as typed") {
    Controller c = connected();
    withPlugin(c);
    CHECK(c.received(esRequest(kFirstId, protocol::EsCommand{.cinematic = true,
                                                             .kind = protocol::EsRequestKind::CINEMATIC,
                                                             .panDegPerSecond = 60}),
                     kT0) ==
          Lines{"EuroScope: cinematic 60",
                "cinematic on: the camera swings to a new aircraft, at up to 60 degrees a second"});
    CHECK(c.outgoing(kT0)->panDegPerSecond == 60);
}

TEST_CASE("range from EuroScope is carried out") {
    Controller c = connected();
    withPlugin(c);
    CHECK(c.received(
              esRequest(kFirstId, protocol::EsCommand{.kind = protocol::EsRequestKind::RANGE, .rangeNm = 10}),
              kT0) ==
          Lines{"EuroScope: range 10", "range 10 NM: an aircraft beyond it is followed until it moves away"});
}

TEST_CASE("status from EuroScope is answered in EuroScope") {
    Controller c = following();
    withPlugin(c);
    c.received(esAsk(kFirstId, protocol::EsRequestKind::STATUS), kT0);
    CHECK(c.esStatus(kT0).value().lines == c.command(console::Status{}, kT0));
}

// --- Answers and notices in EuroScope

TEST_CASE("the answer to a EuroScope request is sent to EuroScope") {
    Controller c = connected();
    withPlugin(c);
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    CHECK(c.esStatus(kT0).value().lines == Lines{"will follow BAW31A once the camera is held"});
}

TEST_CASE("the answer to a console command is not sent to EuroScope") {
    Controller c = connected();
    withPlugin(c);
    c.command(trackCmd("BAW31A"), kT0);
    CHECK(c.esStatus(kT0 + app::kEsStatusEvery).value().lines.empty());
}

TEST_CASE("a notice is sent to EuroScope") {
    Controller c = connected();
    withPlugin(c, kT0 + 1s);
    c.tick(kT0 + app::kPluginSilence + 1ms);
    CHECK(c.esStatus(kT0 + app::kPluginSilence + 1ms).value().lines ==
          Lines{"X-Plane plugin stopped answering"});
}

TEST_CASE("a status resent unchanged carries the same lines") {
    Controller c = connected();
    withPlugin(c);
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    const auto first = c.esStatus(kT0);
    CHECK(c.esStatus(kT0 + app::kEsStatusResend).value().messageId == first.value().messageId);
}

TEST_CASE("new lines get a new message id") {
    Controller c = connected();
    withPlugin(c);
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    const auto first = c.esStatus(kT0);
    c.received(esTrack(kFirstId + 1, "EZY41PR"), kT0);
    CHECK(c.esStatus(kT0).value().messageId == first.value().messageId + 1);
}

TEST_CASE("message ids start above the run's starting id") {
    Controller c(session::Range::standard(), 1765800000000);
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    CHECK(c.esStatus(kT0).value().messageId == 1765800000001);
}

TEST_CASE("more lines than a status carries go in the next one") {
    Controller c = connected();
    withPlugin(c);
    for (std::int64_t i = 0; i < 21; ++i)
        c.received(esTrack(kFirstId + i, i % 2 ? "BAW31A" : "EZY41PR"), kT0);
    c.esStatus(kT0);
    CHECK(c.esStatus(kT0).value().lines.size() == 1);
}

TEST_CASE("a status carries the last request answered") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    CHECK(c.esStatus(kT0).value().answeredId == kFirstId);
}

TEST_CASE("a status names the aircraft followed") {
    Controller c = following();
    withPlugin(c);
    CHECK(c.esStatus(kT0 + app::kEsStatusResend).value().following == "EZY41PR");
}

TEST_CASE("a status names no aircraft when none is followed") {
    Controller c = holding();
    withPlugin(c);
    CHECK_FALSE(c.esStatus(kT0 + app::kEsStatusResend).value().following.has_value());
}

// --- When a status is sent

TEST_CASE("no status is sent before the EuroScope plugin is heard") {
    Controller c = connected();
    CHECK_FALSE(c.esStatus(kT0).has_value());
}

TEST_CASE("an unchanged status is not sent again within a second") {
    Controller c = connected();
    withPlugin(c);
    CHECK_FALSE(c.esStatus(kT0 + app::kEsStatusResend - 1ms).has_value());
}

TEST_CASE("an unchanged status is sent again after a second") {
    Controller c = connected();
    withPlugin(c);
    CHECK(c.esStatus(kT0 + app::kEsStatusResend).has_value());
}

TEST_CASE("a changed aircraft followed waits for the shortest gap between statuses") {
    Controller c = holding();
    withPlugin(c);
    c.command(trackCmd("BAW31A"), kT0);
    CHECK_FALSE(c.esStatus(kT0 + app::kEsStatusEvery - 1ms).has_value());
}

TEST_CASE("a changed aircraft followed is sent after the shortest gap") {
    Controller c = holding();
    withPlugin(c);
    c.command(trackCmd("BAW31A"), kT0);
    CHECK(c.esStatus(kT0 + app::kEsStatusEvery).has_value());
}

// --- The plugin going away

TEST_CASE("the first snapshot from the EuroScope plugin is noticed") {
    Controller c = connected();
    CHECK(c.received(esQuiet(1), kT0) == Lines{"EuroScope plugin connected"});
}

TEST_CASE("a EuroScope plugin that goes quiet is noticed") {
    Controller c = connected();
    c.received(esQuiet(1), kT0);
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0 + app::kEuroScopeSilence);
    CHECK(c.tick(kT0 + app::kEuroScopeSilence + 1ms) == Lines{"EuroScope plugin stopped answering"});
}

TEST_CASE("a EuroScope plugin quiet for less than the limit is still connected") {
    Controller c = connected();
    c.received(esQuiet(1), kT0);
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0 + app::kEuroScopeSilence);
    CHECK(c.tick(kT0 + app::kEuroScopeSilence) == Lines{});
}

TEST_CASE("a EuroScope plugin quiet while EuroScope pauses for 4 s keeps its target") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), kT0 + 4100ms);
    c.tick(kT0 + 4100ms);
    CHECK(c.outgoing(kT0 + 4100ms).value().target == "BAW31A");
}

TEST_CASE("a EuroScope plugin that goes quiet takes its target with it") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), kT0 + app::kEuroScopeSilence);
    c.tick(kT0 + app::kEuroScopeSilence + 1ms);
    CHECK_FALSE(c.outgoing(kT0 + app::kEuroScopeSilence + 1ms).value().target.has_value());
}

TEST_CASE("a EuroScope plugin that goes quiet with its target says the camera stops following it") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0);
    const auto seq = sentSeq(c, kT0);
    c.received(
        report(protocol::CameraHold::HELD, 1, seq, target("BAW31A", protocol::TargetState::TRACKING, 2300)),
        kT0 + app::kEuroScopeSilence);
    CHECK(c.tick(kT0 + app::kEuroScopeSilence + 1ms) ==
          Lines{"EuroScope plugin stopped answering: no longer following BAW31A"});
}

TEST_CASE("a EuroScope plugin that goes quiet leaves the console's target") {
    Controller c = holding();
    c.received(esQuiet(1), kT0);
    c.command(trackCmd("BAW31A"), kT0);
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), kT0 + app::kEuroScopeSilence);
    c.tick(kT0 + app::kEuroScopeSilence + 1ms);
    CHECK(c.outgoing(kT0 + app::kEuroScopeSilence + 1ms).value().target == "BAW31A");
}

TEST_CASE("a EuroScope plugin heard again after going quiet is noticed again") {
    Controller c = connected();
    c.received(esQuiet(1), kT0);
    c.tick(kT0 + app::kEuroScopeSilence + 1ms);
    CHECK(c.received(esQuiet(1), kT0 + app::kEuroScopeSilence + 2ms) == Lines{"EuroScope plugin connected"});
}

// --- Two EuroScopes at once

namespace {

constexpr app::EsPlugin kAir = 50001;
constexpr app::EsPlugin kGround = 50002;

// `c` with two EuroScope plugins heard, and the lines that caused already sent to them.
void withTwoPlugins(Controller& c) {
    for (const auto plugin : {kAir, kGround}) {
        c.received(esQuiet(1), kT0, plugin);
        c.esStatus(kT0, plugin);
    }
}

}  // namespace

TEST_CASE("each of two EuroScope plugins is sent its status, whichever was heard last") {
    Controller c = connected();
    withTwoPlugins(c);
    CHECK(c.euroScopes() == std::vector{kAir, kGround});
    CHECK(c.esStatus(kT0 + app::kEsStatusResend, kAir).has_value());
    CHECK(c.esStatus(kT0 + app::kEsStatusResend, kGround).has_value());
}

TEST_CASE("an aircraft followed from one EuroScope is named to both") {
    Controller c = holding();
    withTwoPlugins(c);
    c.received(esTrack(kFirstId, "BAW31A"), kT0, kAir);
    CHECK(c.esStatus(kT0 + app::kEsStatusEvery, kAir).value().following == "BAW31A");
    CHECK(c.esStatus(kT0 + app::kEsStatusEvery, kGround).value().following == "BAW31A");
}

TEST_CASE("the answer to a request goes only to the EuroScope that made it") {
    Controller c = connected();
    withTwoPlugins(c);
    c.received(esTrack(kFirstId, "BAW31A"), kT0, kAir);
    CHECK(c.esStatus(kT0, kAir).value().lines == Lines{"will follow BAW31A once the camera is held"});
    CHECK(c.esStatus(kT0 + app::kEsStatusEvery, kGround).value().lines.empty());
}

TEST_CASE("a notice is sent to both EuroScopes") {
    Controller c = connected();
    withTwoPlugins(c);
    const auto later = kT0 + app::kPluginSilence + 1ms;
    c.tick(later);
    CHECK(c.esStatus(later, kAir).value().lines == Lines{"X-Plane plugin stopped answering"});
    CHECK(c.esStatus(later, kGround).value().lines == Lines{"X-Plane plugin stopped answering"});
}

TEST_CASE("a request resent by one EuroScope isn't repeated after the other's") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0, kAir);
    c.received(esTrack(kFirstId + 7, "EZY41PR"), kT0, kGround);
    c.received(esTrack(kFirstId, "BAW31A"), kT0 + 1s, kAir);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("a request with the id of another EuroScope's is carried out") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0, kAir);
    c.received(esTrack(kFirstId, "EZY41PR"), kT0, kGround);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("the aircraft followed stays when one of two EuroScopes closes, and goes with the last") {
    Controller c = holding();
    c.received(esTrack(kFirstId, "BAW31A"), kT0, kAir);
    CHECK(c.received(esQuiet(1), kT0 + 2s, kGround) == Lines{"another EuroScope plugin connected"});
    const auto airGone = kT0 + app::kEuroScopeSilence + 1ms;
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), airGone);
    CHECK(c.tick(airGone).back() == "a EuroScope plugin stopped answering: another is still connected");
    CHECK(c.euroScopes() == std::vector{kGround});
    CHECK(c.outgoing(airGone).value().target == "BAW31A");
    const auto bothGone = airGone + 2s;
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), bothGone);
    c.tick(bothGone);
    CHECK_FALSE(c.outgoing(bothGone).value().target.has_value());
}

// --- Named views (issue #44)

TEST_CASE("position save from EuroScope saves the view") {
    Controller c = holding();
    c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0);
    CHECK(c.viewsToSave()->airports.at(0).views.at(0).name == "tower");
}

TEST_CASE("a position save request is shown in the console as typed") {
    Controller c = holding();
    withPlugin(c);
    CHECK(
        c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0).front() ==
        "EuroScope: position save EGKK tower");
}

TEST_CASE("position load from EuroScope moves the camera to the view") {
    Controller c = holding();
    c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0);
    c.command(console::Position{51.0, -0.1, 100}, kT0);
    c.received(esView(kFirstId + 1, protocol::EsRequestKind::POSITION_LOAD, std::nullopt, "tower"), kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(51.154355));
}

TEST_CASE("position list from EuroScope lists the airport's views") {
    Controller c = holding();
    c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0);
    CHECK(c.received(esView(kFirstId + 1, protocol::EsRequestKind::POSITION_LIST, "EGKK", std::nullopt), kT0)
              .back() == "EGKK: tower (default)");
}

TEST_CASE("position default from EuroScope marks the view") {
    Controller c = holding();
    c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0);
    CHECK(c.received(esView(kFirstId + 1, protocol::EsRequestKind::POSITION_DEFAULT, "EGKK", "tower"), kT0)
              .back() == "EGKK tower is the default view");
}

TEST_CASE("position rename from EuroScope renames the view, and is shown as typed") {
    Controller c = holding();
    c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0);
    auto asked = esView(kFirstId + 1, protocol::EsRequestKind::POSITION_RENAME, "EGKK", "tower");
    asked.request->newName = "cab";
    CHECK(c.received(asked, kT0) ==
          Lines{"EuroScope: position rename EGKK tower cab", "renamed EGKK tower to cab"});
}

TEST_CASE("position delete from EuroScope removes the view") {
    Controller c = holding();
    c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0);
    CHECK(c.received(esView(kFirstId + 1, protocol::EsRequestKind::POSITION_DELETE, "EGKK", "tower"), kT0)
              .back() == "removed EGKK tower");
}

TEST_CASE("acquire with a view from EuroScope starts there") {
    Controller c = holding();
    c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_SAVE, "EGKK", "tower"), kT0);
    c.command(console::Release{}, kT0);
    c.received(esView(kFirstId + 1, protocol::EsRequestKind::ACQUIRE, "EGKK", "tower"), kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(51.154355));
}

TEST_CASE("a view request without a name is refused") {
    Controller c = holding();
    CHECK(c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_LOAD, "EGKK", std::nullopt), kT0)
              .back() == "[APP-ES-VIEW] EuroScope asked for a saved view without a usable name");
}

TEST_CASE("a view request with an airport that isn't an ICAO is refused") {
    Controller c = holding();
    CHECK(c.received(esView(kFirstId, protocol::EsRequestKind::POSITION_LOAD, "EG1", "tower"), kT0).back() ==
          "[APP-ES-ICAO] EuroScope named the airport \"EG1\", which isn't an ICAO");
}

// --- The camera on the radar screen

TEST_CASE("the status carries the held camera's place") {
    Controller c = holding();
    withPlugin(c, kT0 + 2s);
    CHECK(c.esStatus(kT0 + 4s)->camera->latDeg == doctest::Approx(51.154355));
}

TEST_CASE("the status carries the held camera's heading") {
    Controller c = holding();
    withPlugin(c, kT0 + 2s);
    CHECK(c.esStatus(kT0 + 4s)->camera->headingDeg == doctest::Approx(269));
}

TEST_CASE("the status carries no camera while it isn't held") {
    Controller c = connected();
    withPlugin(c);
    CHECK_FALSE(c.esStatus(kT0 + 2s)->camera.has_value());
}

TEST_CASE("a moved camera is sent after the short wait") {
    Controller c = holding();
    withPlugin(c);
    c.command(console::Position{53.361379, -2.271891, 132.6}, kT0);
    CHECK(c.esStatus(kT0 + app::kEsStatusEvery)->camera->latDeg == doctest::Approx(53.361379));
}

// --- Saved views on the radar screen

namespace {

void saveHere(Controller& c, const char* icao, const char* name) {
    c.command(console::SaveView{{session::Icao::parse(icao), *session::ViewName::parse(name)}}, kT0);
}

}  // namespace

TEST_CASE("the status carries the saved views near the camera") {
    Controller c = holding();
    saveHere(c, "EGKK", "tower");
    withPlugin(c);
    CHECK(c.esStatus(kT0 + 2s)->views->at(0).name == "tower");
}

TEST_CASE("a saved view the held camera is at is active") {
    Controller c = holding();
    saveHere(c, "EGKK", "tower");
    withPlugin(c);
    CHECK(c.esStatus(kT0 + 2s)->views->at(0).active);
}

TEST_CASE("a saved view the camera moved away from isn't active") {
    Controller c = holding();
    saveHere(c, "EGKK", "tower");
    c.command(console::Position{51.16, -0.18, 150}, kT0);
    withPlugin(c);
    CHECK_FALSE(c.esStatus(kT0 + 2s)->views->at(0).active);
}

TEST_CASE("no saved view is active while the camera isn't held") {
    Controller c = connected();
    saveHere(c, "EGKK", "tower");
    withPlugin(c);
    CHECK_FALSE(c.esStatus(kT0 + 2s)->views->at(0).active);
}

TEST_CASE("saved views far from the camera aren't sent") {
    Controller c = holding();
    c.load(protocol::SavedViews{
        {protocol::AirportViews{
            std::nullopt, "EGCC", {{"tower", protocol::View{124.9, 240, 53.361379, -2.271891, -3, 4}}}}},
        std::nullopt,
        std::nullopt,
        std::nullopt,
        std::nullopt});
    withPlugin(c);
    CHECK_FALSE(c.esStatus(kT0 + 2s)->views.has_value());
}

TEST_CASE("at most 16 saved views are sent, the nearest") {
    Controller c = holding();
    std::vector<protocol::NamedView> views;
    for (int i = 0; i < 20; ++i)
        views.push_back(
            {"v" + std::to_string(i), protocol::View{100, 0, 51.154355 + i * 0.001, -0.183988, 0, 1}});
    c.load(protocol::SavedViews{{protocol::AirportViews{std::nullopt, "EGKK", views}},
                                std::nullopt,
                                std::nullopt,
                                std::nullopt,
                                std::nullopt});
    withPlugin(c);
    const auto sent = *c.esStatus(kT0 + 2s)->views;
    CHECK((sent.size() == app::kEsMaxViews && sent.back().name == "v15"));
}

TEST_CASE("a newly saved view is sent after the short wait") {
    Controller c = holding();
    withPlugin(c);
    saveHere(c, "EGKK", "tower");
    CHECK(c.esStatus(kT0 + app::kEsStatusEvery)->views.has_value());
}

// --- The label (ADR 0015)

namespace {

// Follows EZY41PR with the label on, and hears EuroScope's `flight`.
Controller labelled(std::optional<protocol::EsFlight> flight) {
    Controller c = following();
    c.command(console::Label{console::LabelMode::On}, kT0);
    auto request = esQuiet(1);
    request.flight = std::move(flight);
    c.received(request, kT0);
    return c;
}

const protocol::EsFlight kFlight{
    .aircraftType = "A20N", .callsign = "EZY41PR", .destination = "EGCC", .origin = "LEMG"};

}  // namespace

TEST_CASE("the label has the route and type of EuroScope's flight plan") {
    CHECK(labelled(kFlight).label().value().card ==
          label::Card{"EZY41PR", "EZY", "easyJet", label::Airport{"AGP", "Málaga"},
                      label::Airport{"MAN", "Manchester"}, "A20N", "", "1.2 nm away"});
}

TEST_CASE("the label has the aircraft's altitude") {
    Controller c = labelled(kFlight);
    auto t = target("EZY41PR", protocol::TargetState::TRACKING, 2300);
    t.altM = 519;
    c.received(report(protocol::CameraHold::HELD, 1, 2, t), kT0 + 1ms);
    CHECK(c.label().value().card.altitude == "1,700 ft");
}

TEST_CASE("status says the label's route, or why it has none") {
    const auto line = [](Controller c) { return c.command(console::Status{}, kT0).at(5); };
    CHECK(line(labelled(kFlight)) == "labels: on, LEMG to EGCC (from EuroScope)");
    CHECK(line(labelled(std::nullopt)) == "labels: on, looking up the route");
    const auto looked = [&](vatsim::Answer answer) {
        Controller c = labelled(std::nullopt);
        c.planAnswered("EZY41PR", std::move(answer));
        return line(std::move(c));
    };
    CHECK(looked(vatsim::Looking{}) == "labels: on, looking up the route");
    CHECK(looked(vatsim::NoPlan{}) ==
          "labels: on, with no route: neither EuroScope nor VATSIM has a flight plan for EZY41PR");
    CHECK(looked(vatsim::Failure{"timed out"}) ==
          "labels: on, with no route: VATSIM's data can't be read (timed out)");
    CHECK(looked(vatsim::Plan{"", "", "A20N"}) ==
          "labels: on, with no route: EZY41PR's flight plan on VATSIM has none");
    CHECK(looked(vatsim::Plan{"LEMG", "", ""}) == "labels: on, LEMG to ? (from VATSIM)");
}

TEST_CASE("a route is wanted only for a label EuroScope gives none") {
    CHECK(labelled(std::nullopt).planWanted() == "EZY41PR");
    CHECK_FALSE(labelled(kFlight).planWanted());
    CHECK_FALSE(following().planWanted());  // the label is off
    auto noRoute = kFlight;
    noRoute.origin.reset();
    noRoute.destination.reset();
    CHECK(labelled(noRoute).planWanted() == "EZY41PR");
}

TEST_CASE("without EuroScope the label has the route and type of VATSIM's data") {
    Controller c = labelled(std::nullopt);
    c.planAnswered("EZY41PR", vatsim::Plan{"LEMG", "EGCC", "A20N"});
    const auto card = c.label().value().card;
    CHECK(card.origin == label::Airport{"AGP", "Málaga"});
    CHECK(card.destination == label::Airport{"MAN", "Manchester"});
    CHECK(card.aircraft == "A20N");
}

TEST_CASE("the radio callsign on VATSIM stands in for an airline not known, with EuroScope's route too") {
    Controller c = following("FHA12");
    c.command(console::Label{console::LabelMode::On}, kT0);
    auto request = esQuiet(1);
    request.flight = kFlight;
    request.flight->callsign = "FHA12";
    c.received(request, kT0);
    CHECK(c.planWanted() == "FHA12");
    CHECK(c.label().value().card.airline.empty());
    c.planAnswered("FHA12", vatsim::Plan{"EGLL", "KJFK", "B772", "HOLIDAY"});
    const auto card = c.label().value().card;
    CHECK(card.airline == "HOLIDAY");
    CHECK(card.origin == label::Airport{"AGP", "Málaga"});
}
TEST_CASE("the operator stands in for an airline not known, but not for the radio callsign") {
    Controller c = following("XMS1");
    c.command(console::Label{console::LabelMode::On}, kT0);
    const auto card = [&](const char* radio, const char* flownBy) {
        c.planAnswered("XMS1", vatsim::Plan{"EGLL", "EFKT", "A320", radio, flownBy});
        return c.label().value().card;
    };
    CHECK(card("", "BAW").airline == "British Airways");
    CHECK(card("", "BAW").airlineCode == "BAW");  // for its logo
    CHECK(card("SANTA", "BAW").airline == "SANTA");
    CHECK(card("SANTA", "BAW").airlineCode == "XMS");
    CHECK(card("", "QQQ").airline.empty());
    CHECK(card("", "QQQ").airlineCode == "XMS");
}
TEST_CASE("an airline's own name wins over the radio callsign") {
    Controller c = labelled(std::nullopt);
    c.planAnswered("EZY41PR", vatsim::Plan{"LEMG", "EGCC", "A20N", "EASY"});
    CHECK(c.label().value().card.airline == "easyJet");
}

TEST_CASE("EuroScope's flight plan wins over VATSIM's data") {
    Controller c = labelled(kFlight);
    c.planAnswered("EZY41PR", vatsim::Plan{"EGLL", "KJFK", "B772"});
    const auto card = c.label().value().card;
    CHECK(card.origin == label::Airport{"AGP", "Málaga"});
    CHECK(card.aircraft == "A20N");
}

TEST_CASE("VATSIM's plan for another aircraft isn't used") {
    Controller c = labelled(std::nullopt);
    c.planAnswered("BAW31A", vatsim::Plan{"LEMG", "EGCC", "A20N"});
    CHECK_FALSE(c.label().value().card.origin.has_value());
}

TEST_CASE("another aircraft's flight plan isn't used") {
    auto other = kFlight;
    other.callsign = "BAW31A";
    CHECK_FALSE(labelled(other).label().value().card.origin.has_value());
}

TEST_CASE("without a flight plan the label has no route") {
    CHECK_FALSE(labelled(std::nullopt).label().value().card.origin.has_value());
}

TEST_CASE("the flight plan goes when EuroScope stops answering") {
    Controller c = labelled(kFlight);
    const auto later = kT0 + app::kEuroScopeSilence + 1ms;
    // The sim keeps answering meanwhile.
    c.received(
        report(protocol::CameraHold::HELD, 1, 2, target("EZY41PR", protocol::TargetState::TRACKING, 2300)),
        later);
    c.tick(later);
    CHECK_FALSE(c.label().value().card.origin.has_value());
}

TEST_CASE("a EuroScope without the flight plan leaves the label the other's") {
    Controller c = labelled(kFlight);
    c.received(esQuiet(1), kT0, kGround);
    CHECK(c.label().value().card.origin == label::Airport{"AGP", "Málaga"});
    CHECK(c.label().value().card.aircraft == "A20N");
}

TEST_CASE("label from EuroScope turns it on") {
    Controller c = following();
    c.received(esRequest(kFirstId, protocol::EsCommand{.kind = protocol::EsRequestKind::LABEL,
                                                       .label = protocol::EsLabel::ON}),
               kT0);
    CHECK(c.label().has_value());
}

TEST_CASE("label from EuroScope without on or off is an error") {
    Controller c = connected();
    CHECK(c.received(esAsk(kFirstId, protocol::EsRequestKind::LABEL), kT0).back() ==
          "[APP-ES-LABEL] EuroScope asked for the label without a setting");
}

// --- `label all`

namespace {

// Holds MSFS's camera with two other aircraft near it.
Controller labelledAll(console::LabelMode mode = console::LabelMode::All) {
    Controller c(session::Range::standard());
    sim::Report r;
    c.received(sim::Sim::Msfs, r, kT0);
    c.command(console::Label{mode}, kT0);
    c.command(console::Acquire{}, kT0);
    const auto intent = c.outgoing(kT0).value();
    r.acquireId = intent.acquireId;
    r.appliedSeq = intent.seq;
    r.camera = sim::Camera::Acquired;
    r.view = kTowerView;
    r.neighbours = {{.callsign = "BAW613", .airframe = {"A319", 34}, .altM = 884, .rangeM = 1000},
                    {.callsign = "GABCD", .airframe = {}, .altM = 0, .active = false, .rangeM = 2000}};
    c.received(sim::Sim::Msfs, r, kT0 + 1ms);
    return c;
}

const vatsim::Plan kPlan{.origin = "EGLL", .destination = "OMDB", .aircraftType = "A320", .wake = "M"};
const vatsim::Plan* planOf(const std::string& callsign) { return callsign == "BAW613" ? &kPlan : nullptr; }

}  // namespace

TEST_CASE("label all tags the other aircraft with their plans from VATSIM's data") {
    const auto tags = labelledAll().tags(planOf);
    REQUIRE(tags.size() == 2);
    CHECK(tags[0].callsign == "BAW613");
    CHECK(tags[0].aircraft == "A320");
    CHECK(tags[0].route == "LHR - DXB");
    CHECK(tags[0].altitude == "2,900 ft");
    CHECK(tags[1].callsign == "GABCD");
    CHECK(tags[1].route.empty());
}
TEST_CASE("label all tags the other aircraft X-Plane's plugin reports") {
    Controller c = following();
    c.command(console::Label{console::LabelMode::All}, kT0);
    const auto intent = c.outgoing(kT0).value();
    CHECK(intent.others == protocol::Others::ALL);
    auto state = report(protocol::CameraHold::HELD, intent.acquireId, intent.seq,
                        target("EZY41PR", protocol::TargetState::TRACKING, 1000));
    state.others = protocol::OthersReport{.aircraft = {{.aircraftType = "A319",
                                                        .altM = 884,
                                                        .callsign = "BAW613",
                                                        .rangeM = 1000,
                                                        .rightShare = 0.25,
                                                        .spanM = 34,
                                                        .upShare = -0.1}},
                                          .zoom = 2};
    c.received(state, kT0);
    const auto tags = c.tags(planOf);
    REQUIRE(tags.size() == 1);
    CHECK(tags[0].callsign == "BAW613");
    CHECK(tags[0].altitude == "2,900 ft");
    CHECK(tags[0].spot.rightShare == 0.25);
    CHECK(tags[0].spot.upShare == -0.1);
    CHECK(tags[0].spot.spanShare == doctest::Approx(34 * 2 / (rig::kViewWidthPerRange * 1000)));
}
TEST_CASE("the X-Plane plugin is asked for the aircraft the labels are for") {
    Controller c = following();
    CHECK_FALSE(c.outgoing(kT0 + 1s)->others);
    const auto asked = [&](console::LabelMode mode) {
        c.command(console::Label{mode}, kT0);
        return c.outgoing(kT0).value().others;
    };
    CHECK(asked(console::LabelMode::Active) == protocol::Others::ACTIVE);
    CHECK(asked(console::LabelMode::All) == protocol::Others::ALL);
    CHECK(asked(console::LabelMode::On) == std::nullopt);
}

namespace {

// Follows EZY41PR in X-Plane with BAW613 near it, with a plugin that draws the labels, or doesn't.
Controller labelledInXplane(std::optional<bool> drawsLabels = true) {
    Controller c = following();
    c.command(console::Label{console::LabelMode::All}, kT0);
    const auto intent = c.outgoing(kT0).value();
    auto state = report(protocol::CameraHold::HELD, intent.acquireId, intent.seq,
                        target("EZY41PR", protocol::TargetState::TRACKING, 1000));
    state.others = protocol::OthersReport{
        .aircraft = {{.altM = 884, .callsign = "BAW613", .rangeM = 1000, .rightShare = 0, .upShare = 0}},
        .zoom = 1};
    state.drawsLabels = drawsLabels;
    c.received(state, kT0);
    return c;
}

}  // namespace

TEST_CASE("an X-Plane plugin that draws the labels is sent their look and flights") {
    Controller c = labelledInXplane();
    CHECK(c.xplaneDrawsLabels());
    const auto labels = c.xplaneLabels(planOf, true, kT0).value();
    CHECK(labels.style == protocol::LabelStyle::CARD);
    CHECK(labels.night);
    REQUIRE(labels.flights.size() == 2);
    CHECK(labels.flights[0].callsign == "BAW613");
    CHECK(labels.flights[0].origin == "EGLL");
    CHECK(labels.flights[0].aircraftType == "A320");
    CHECK(labels.flights[0].wake == "M");
    CHECK(labels.flights[1].callsign == "EZY41PR");
}
TEST_CASE("the labels are sent again when they change, and once a second") {
    Controller c = labelledInXplane();
    c.xplaneLabels(planOf, false, kT0);
    CHECK_FALSE(c.xplaneLabels(planOf, false, kT0 + 999ms).has_value());
    CHECK(c.xplaneLabels(planOf, false, kT0 + 1s).has_value());
    CHECK(c.xplaneLabels(planOf, true, kT0 + 1001ms).has_value());
    c.command(console::SetLabelStyle{console::LabelStyle::Radar}, kT0);
    CHECK(c.xplaneLabels(planOf, true, kT0 + 1002ms).value().style == protocol::LabelStyle::RADAR);
}
TEST_CASE("the X-Plane plugin is told when the labels are off") {
    Controller c = labelledInXplane();
    c.xplaneLabels(planOf, false, kT0);
    c.command(console::Label{console::LabelMode::Off}, kT0);
    const auto labels = c.xplaneLabels(planOf, false, kT0).value();
    CHECK_FALSE(labels.style.has_value());
    CHECK(labels.flights.empty());
}
TEST_CASE("a plugin that doesn't draw the labels isn't sent them") {
    for (const auto draws : {std::optional<bool>{}, std::optional(false)}) {
        Controller c = labelledInXplane(draws);
        CHECK_FALSE(c.xplaneDrawsLabels());
        CHECK_FALSE(c.xplaneLabels(planOf, false, kT0).has_value());
    }
}
TEST_CASE("a flight plan's words too long for X-Plane's label are left out") {
    const vatsim::Plan odd{.origin = "NOWHERE-LAND", .destination = "OMDB", .aircraftType = "H/B744/L"};
    Controller c = labelledInXplane();
    const auto labels = c.xplaneLabels([&](const std::string&) { return &odd; }, false, kT0).value();
    CHECK(labels.flights[0].origin.empty());
    CHECK(std::holds_alternative<link::ToXplane>(link::parseToXplane(link::encode(labels))));
}
TEST_CASE("label on tags no other aircraft") {
    CHECK(labelledAll(console::LabelMode::On).tags(planOf).empty());
}
TEST_CASE("the other aircraft lose their tags with the camera") {
    Controller c = labelledAll();
    c.command(console::Release{}, kT0 + 2ms);
    CHECK(c.tags(planOf).empty());
}
TEST_CASE("label all from EuroScope also labels the aircraft followed") {
    Controller c = following();
    c.received(esRequest(kFirstId, protocol::EsCommand{.kind = protocol::EsRequestKind::LABEL,
                                                       .label = protocol::EsLabel::ALL}),
               kT0);
    CHECK(c.labelsOthers());
    CHECK(c.label().has_value());
    CHECK(c.command(console::Status{}, kT0).at(5) == "labels: all, looking up the route");
}
TEST_CASE("label active leaves out parked aircraft") {
    CHECK(labelledAll(console::LabelMode::Active).tags(planOf).size() == 1);
    CHECK(labelledAll(console::LabelMode::Active).tags(planOf).at(0).callsign == "BAW613");
}
TEST_CASE("the labels are dark at night in the sim, wherever the camera is") {
    using namespace std::chrono;
    const label::Utc noon = sys_days{2026y / 12 / 27} + 12h, midnight = sys_days{2026y / 12 / 27} + 0h;
    Controller c = labelledAll();
    CHECK_FALSE(c.labelsNight(noon));
    CHECK(c.labelsNight(midnight));  // the sim doesn't say, so the real time counts
    sim::Report r;
    r.view = kTowerView;
    r.time = midnight;
    c.received(sim::Sim::Msfs, r, kT0 + 2ms);
    CHECK(c.labelsNight(noon));
}
TEST_CASE("the labels' look can be set, from EuroScope too") {
    using namespace std::chrono;
    const label::Utc noon = sys_days{2026y / 12 / 27} + 12h;
    Controller c = labelledAll();
    CHECK(c.command(console::SetLabelLook{console::LabelLook::Night}, kT0) ==
          Lines{"labels night: dark at any time"});
    CHECK(c.labelsNight(noon));
    CHECK(c.command(console::Status{}, kT0).at(5) == "labels: all; always the night look");
    c.received(esRequest(kFirstId, protocol::EsCommand{.kind = protocol::EsRequestKind::LABEL,
                                                       .label = protocol::EsLabel::AUTO}),
               kT0);
    CHECK_FALSE(c.labelsNight(noon));
    CHECK(c.labelsOthers());  // which aircraft have a label is left alone
}

// --- `labels radar`

namespace {

std::vector<label::RadarTag> boxesOf(const Controller& c) { return c.radarTags(planOf); }

}  // namespace

TEST_CASE("labels radar shows a controller's box in place of the card") {
    Controller c = labelled(kFlight);
    CHECK(boxesOf(c).empty());
    c.command(console::SetLabelStyle{console::LabelStyle::Radar}, kT0);
    CHECK_FALSE(c.label().has_value());
    REQUIRE(boxesOf(c).size() == 1);
    CHECK(boxesOf(c)[0].callsign == "EZY41PR");
    CHECK(boxesOf(c)[0].aircraft == "A20N");
    CHECK(boxesOf(c)[0].distance == "1.2");
    CHECK(boxesOf(c)[0].followed);
    CHECK(c.command(console::Status{}, kT0).at(5) ==
          "labels: on, LEMG to EGCC (from EuroScope); in the radar style");
    c.command(console::SetLabelStyle{console::LabelStyle::Card}, kT0);
    CHECK(c.label().has_value());
    CHECK(boxesOf(c).empty());
}
TEST_CASE("labels radar turns the labels on, and labels all keeps the style") {
    Controller c = labelledAll(console::LabelMode::Off);
    CHECK(c.command(console::SetLabelStyle{console::LabelStyle::Radar}, kT0)
              .at(0)
              .ends_with("; shown on the aircraft followed"));
    CHECK(c.labelsWanted());
    CHECK(c.command(console::SetLabelStyle{console::LabelStyle::Radar}, kT0) ==
          Lines{"labels already radar"});
    c.command(console::Label{console::LabelMode::All}, kT0);
    CHECK(c.tags(planOf).empty());
    const auto boxes = boxesOf(c);
    REQUIRE(boxes.size() == 2);
    CHECK(boxes[0].callsign == "BAW613");
    CHECK(boxes[0].aircraft == "A320");
    CHECK(boxes[0].wake == "M");
    CHECK(boxes[0].altitude == "A029");
    CHECK_FALSE(boxes[0].followed);
    c.command(console::Label{console::LabelMode::Active}, kT0);
    CHECK(boxesOf(c).size() == 1);
}
TEST_CASE("the wake category is EuroScope's, or else VATSIM's, which is asked only without it") {
    auto flight = kFlight;
    Controller without = labelled(flight);
    without.command(console::SetLabelStyle{console::LabelStyle::Radar}, kT0);
    CHECK(without.planWanted() == "EZY41PR");
    without.planAnswered("EZY41PR", kPlan);
    CHECK(boxesOf(without).at(0).wake == "M");
    flight.wake = "H";
    Controller with = labelled(flight);
    with.command(console::SetLabelStyle{console::LabelStyle::Radar}, kT0);
    CHECK_FALSE(with.planWanted().has_value());
    with.planAnswered("EZY41PR", kPlan);
    CHECK(boxesOf(with).at(0).wake == "H");
}
TEST_CASE("the box says whether the aircraft climbs") {
    Controller c = labelled(kFlight);
    c.command(console::SetLabelStyle{console::LabelStyle::Radar}, kT0);
    auto t = target("EZY41PR", protocol::TargetState::TRACKING, 2300);
    t.altM = 500;
    c.received(report(protocol::CameraHold::HELD, 1, 2, t), kT0 + 1s);
    t.altM = 470;
    c.received(report(protocol::CameraHold::HELD, 1, 3, t), kT0 + 5s);
    CHECK(boxesOf(c).at(0).trend == label::Trend::Descending);
}
TEST_CASE("the label settings are given by name to keep, and restored") {
    Controller c(session::Range::standard());
    CHECK(c.labelSettings() == "card off auto");
    c.restoreLabels("radar all night");
    CHECK(c.labelsRadar());
    CHECK(c.labelSettings() == "radar all night");
    c.restoreLabels("nonsense");
    CHECK(c.labelSettings() == "radar all night");
}
TEST_CASE("the style alone, as Spyglass 0.2.1 kept it, leaves the labels off") {
    Controller c(session::Range::standard());
    c.restoreLabels("radar");
    CHECK(c.labelSettings() == "radar off auto");
    CHECK(c.command(console::Status{}, kT0).at(5) == "labels: off; in the radar style");
}
TEST_CASE("labels kept on stay off where Spyglass can't draw them") {
    Controller c(session::Range::standard(), 0, sim::Sim::XPlane);
    c.restoreLabels("radar all night");
    CHECK(c.labelSettings() == "radar off night");
}
TEST_CASE("labels radar from EuroScope sets the style") {
    Controller c = following();
    c.received(esRequest(kFirstId, protocol::EsCommand{.kind = protocol::EsRequestKind::LABEL,
                                                       .label = protocol::EsLabel::RADAR}),
               kT0);
    CHECK(c.labelsRadar());
    CHECK(c.labelsWanted());
}
