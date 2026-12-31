// The app's side of its window: requests in, states and the log out (ADR 0021 rule 4).
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "../support/app_fixtures.h"
#include "spyglass/app/controller.h"
#include "spyglass/app/ui_link.h"
#include "spyglass/link/link.h"

using namespace spyglass;
using namespace spyglass::testing;
using app::Controller;
using app::UiLink;
using nlohmann::json;

namespace {

protocol::UiRequest chooses(std::int64_t id, std::optional<std::string> command,
                            std::optional<protocol::UiPress> press = std::nullopt) {
    return {.command = std::move(command),
            .id = id,
            .press = press,
            .type = protocol::UiRequestType::UI_REQUEST,
            .v = protocol::schema::kLinkVersion};
}

Controller shownIn(Controller c) {
    c.windowShown(true);
    return c;
}

protocol::UiState stateNow(Controller& c, app::Clock::time_point now = kT0 + 1s) {
    return c.uiState(now).value();
}

const UiLink::WallClock::time_point kWall{std::chrono::milliseconds(1'700'000'000'123)};

}  // namespace

TEST_CASE("the window's commands do what the same typed command does") {
    Controller c = shownIn(holding());
    const auto shown = c.received(chooses(1, "track BAW31A"), kT0);
    CHECK(shown.at(0) == "Window: track BAW31A");
    CHECK(c.outgoing(kT0)->target == "BAW31A");
}

TEST_CASE("an answer names its request and says what the terminal does") {
    Controller c = shownIn(connected());
    CHECK_FALSE(stateNow(c).answer);
    c.received(chooses(7, "autozoom wide"), kT0 + 1s);
    const auto s = stateNow(c, kT0 + 2s);
    REQUIRE(s.answer);
    CHECK(s.answer->id == 7);
    CHECK(s.answer->lines ==
          Lines{"auto-zoom wide: the zoom follows the target's distance, with room around it"});
    CHECK(s.autoZoom == protocol::EsAutoZoom::ON);
}

TEST_CASE("the window is told of a command that isn't one") {
    Controller c = shownIn(connected());
    c.received(chooses(1, "fly away"), kT0);
    CHECK(stateNow(c).answer->lines.size() == 1);
}

TEST_CASE("the window can't share views yet, and says so") {
    Controller c = shownIn(connected());
    CHECK(c.received(chooses(1, "position export all"), kT0).back() ==
          "views can only be shared from the terminal so far");
}

TEST_CASE("the window is told how far away an aircraft can be followed") {
    Controller c = shownIn(connected());
    c.received(chooses(1, "range 12"), kT0);
    CHECK(stateNow(c).rangeNm == 12);
}

TEST_CASE("the window can close Spyglass") {
    Controller c = shownIn(connected());
    c.received(chooses(1, "quit"), kT0);
    CHECK(c.quitting());
}

TEST_CASE("the window's look presses act as the sim's keys do, and only while the camera is held") {
    Controller c = shownIn(holding());
    c.received(chooses(1, "track BAW31A"), kT0);
    c.received(chooses(2, std::nullopt, protocol::UiPress{.lookRight = 2, .lookUp = 0, .zoomIn = 0}), kT0);
    CHECK(c.outgoing(kT0)->nudge.rightShare == doctest::Approx(-2 * app::kNudgeStep));
    CHECK(stateNow(c).moved);
    Controller free = shownIn(connected());
    free.received(chooses(1, std::nullopt, protocol::UiPress{.lookRight = 2, .lookUp = 0, .zoomIn = 0}), kT0);
    CHECK_FALSE(stateNow(free).moved);
}

TEST_CASE("a state goes to the window on a change, at most ten times a second") {
    Controller c = shownIn(connected());
    CHECK(c.uiState(kT0)->seq == 0);
    CHECK_FALSE(c.uiState(kT0 + 2s));
    c.received(chooses(1, "autozoom wide"), kT0 + 2s);
    CHECK_FALSE(c.uiState(kT0 + 2s + 50ms));
    CHECK(c.uiState(kT0 + 2s + 100ms)->seq == 1);
}

TEST_CASE("a window that doesn't show gets nothing, and everything once it does") {
    Controller c = connected();
    CHECK_FALSE(c.uiState(kT0));
    c.windowShown(true);
    CHECK(c.uiState(kT0));
    c.windowShown(false);
    CHECK_FALSE(c.uiState(kT0 + 1s));
    c.windowShown(true);
    CHECK(c.uiState(kT0 + 2s));
}

TEST_CASE("the window is told the sim, the camera and the aircraft followed") {
    Controller c = shownIn(following("BAW31A"));
    const auto s = stateNow(c);
    CHECK(s.sim == protocol::UiSim::XPLANE);
    CHECK_FALSE(s.euroScope);
    CHECK(s.camera == protocol::BrowserCamera::HELD);
    REQUIRE(s.cameraAt);
    CHECK(s.cameraAt->latDeg == doctest::Approx(kTowerView.latDeg));
    REQUIRE(s.following);
    CHECK(s.following->callsign == "BAW31A");
    CHECK(s.following->distanceNm == doctest::Approx(1.2));
    CHECK(s.following->found);
    CHECK_FALSE(s.following->origin);
}

TEST_CASE("the window has the followed aircraft's route looked up, labels or not") {
    Controller c = following("BAW31A");
    CHECK_FALSE(c.planWanted());
    c.windowShown(true);
    CHECK(c.planWanted() == "BAW31A");
    c.planAnswered("BAW31A", vatsim::Plan{.origin = "EGLL", .destination = "KJFK", .aircraftType = "A35K"});
    const auto s = stateNow(c);
    CHECK(s.following->origin == "EGLL");
    CHECK(s.following->destination == "KJFK");
    CHECK(s.following->aircraftType == "A35K");
}

TEST_CASE("the sim is asked for the aircraft nearby only while the window shows") {
    Controller c = holding();
    CHECK_FALSE(c.nearbyWanted());
    c.windowShown(true);
    CHECK(c.nearbyWanted());
    c.tick(kT0);
    CHECK(c.outgoing(kT0)->nearbyNm == app::kNearbyNm);
    c.windowShown(false);
    c.tick(kT0);
    CHECK_FALSE(c.outgoing(kT0)->nearbyNm);
}

TEST_CASE("the window gets the aircraft nearby") {
    Controller c = shownIn(holding());
    c.tick(kT0);
    c.received(nearbyAre({{.aircraftType = "A320",
                           .bearingDeg = 271.5,
                           .callsign = "EZY1",
                           .headingDeg = 91,
                           .phase = protocol::AircraftPhase::TAXI,
                           .rangeM = 1852}}));
    const auto s = stateNow(c);
    REQUIRE(s.nearby.size() == 1);
    CHECK(s.nearby[0].callsign == "EZY1");
    CHECK(s.nearby[0].distanceNm == doctest::Approx(1));
    CHECK(s.nearby[0].bearingDeg == 271.5);
    CHECK(s.nearby[0].phase == protocol::AircraftPhase::TAXI);
}

TEST_CASE("the window is told where the camera looks now, and how wide, whatever its saved view") {
    Controller c = shownIn(holding());
    auto r = report(protocol::CameraHold::HELD, 1, sentSeq(c, kT0));
    r.gaze = protocol::XplaneGaze{.headingDeg = 359.7, .widthDeg = 12.3};
    c.received(r, kT0);
    const auto at = stateNow(c).cameraAt;
    CHECK(at->headingDeg == 0);
    CHECK(at->widthDeg == 12.5);
    // An older plugin doesn't say.
    r.gaze.reset();
    c.received(r, kT0);
    CHECK(stateNow(c, kT0 + 2s).cameraAt->headingDeg == kTowerView.headingDeg);
}

TEST_CASE("the window is told where the aircraft nearby are once a second") {
    Controller c = shownIn(holding());
    const auto isAt = [&](double bearing) {
        c.received(nearbyAre({{.bearingDeg = bearing, .callsign = "EZY1", .rangeM = 1852}}));
    };
    isAt(10);
    CHECK(stateNow(c).nearby.at(0).bearingDeg == 10);
    isAt(20);
    CHECK_FALSE(c.uiState(kT0 + 1500ms));
    CHECK(stateNow(c, kT0 + 2s).nearby.at(0).bearingDeg == 20);
    c.command(console::Release{}, kT0);
    CHECK(stateNow(c, kT0 + 3s).nearby.empty());
}

TEST_CASE("the map asks for the aircraft out to its edge, and keeps its ranges between runs") {
    Controller c = shownIn(holding());
    auto wide = chooses(1, std::nullopt);
    wide.map = protocol::UiNewMap{.rangeNm = 20, .rangesNm = {0.5, 2.5, 8, 20}, .shown = true};
    CHECK(c.received(wide, kT0).empty());
    c.tick(kT0);
    CHECK(c.outgoing(kT0)->nearbyNm == 30);
    CHECK(stateNow(c).map.rangesNm == std::vector<double>{0.5, 2.5, 8, 20});
    CHECK(c.mapSettings() == "0.5 2.5 8 20 20 shown");
    Controller next = connected();
    next.restoreMap(c.mapSettings());
    CHECK(next.mapSettings() == c.mapSettings());
    next.restoreMap("1 2 x");
    CHECK(next.mapSettings() == c.mapSettings());
    wide.map->shown = false;
    c.received(wide, kT0);
    CHECK(c.nearbyNm() == app::kNearbyNm);
}

TEST_CASE("ranges the map can't have are refused") {
    for (const std::vector<double>& ranges :
         {std::vector<double>{1, 3, 3, 10}, {10, 5, 3, 1}, {0.4, 3, 5, 10}, {3, 5, 10, 41}, {1, 2, 5, 10}}) {
        Controller c = shownIn(connected());
        auto bad = chooses(1, std::nullopt);
        bad.map = protocol::UiNewMap{.rangeNm = 3, .rangesNm = ranges, .shown = true};
        CHECK(c.received(bad, kT0).size() == 1);
        CHECK(c.mapSettings() == "1 3 5 10 3 shown");
    }
}

TEST_CASE("ui on and off open and close the window, and are kept between runs") {
    Controller c = connected();
    CHECK_FALSE(c.uiWanted());
    CHECK(c.command(console::Ui{false}, kT0) == std::vector<std::string>{"ui already off"});
    c.command(console::Ui{true}, kT0);
    CHECK(c.uiWanted());
    CHECK(c.command(console::Ui{true}, kT0) == std::vector<std::string>{"ui already on"});
    Controller next = connected();
    next.restoreUi(c.uiSetting());
    CHECK(next.uiWanted());
    c.command(console::Ui{false}, kT0);
    CHECK_FALSE(c.uiWanted());
    next.restoreUi(c.uiSetting());
    CHECK_FALSE(next.uiWanted());
}

TEST_CASE("a window that failed is opened again when asked for, and at the next start") {
    Controller c = connected();
    c.command(console::Ui{true}, kT0);
    CHECK(c.uiFailed("this PC has no WebView2").size() == 1);
    CHECK_FALSE(c.uiWanted());
    CHECK(c.uiSetting() == "on");
    c.command(console::Ui{true}, kT0);
    CHECK(c.uiWanted());
}

TEST_CASE("the window gets the saved views and which is the airport's default") {
    Controller c = shownIn(holding());
    c.received(chooses(1, "position save EGKK tower"), kT0);
    c.received(chooses(2, "position save EGKK apron"), kT0);
    c.received(chooses(3, "position default EGKK apron"), kT0);
    const auto s = stateNow(c);
    CHECK(s.airport == "EGKK");
    REQUIRE(s.views.size() == 2);
    for (const auto& v : s.views) CHECK(v.isDefault == (v.name == "apron"));
}

TEST_CASE("a state fits its schema, and is sent as UTF-8 whatever it holds") {
    Controller c = shownIn(following());
    c.received(chooses(1, "caf\xe9"), kT0);
    const auto text = link::encode(stateNow(c));
    CHECK_FALSE(json::parse(text, nullptr, false).is_discarded());
}

TEST_CASE("a request from the page is checked") {
    const auto good = link::parseUiRequest(
        R"({"v":2,"type":"uiRequest","id":1,"command":"release","press":null,"map":null,"theme":null})");
    CHECK(std::get<protocol::UiRequest>(good).command == "release");
    const auto bad = link::parseUiRequest(
        R"({"v":2,"type":"uiRequest","id":0,"command":null,"press":null,"map":null,"theme":null})");
    CHECK(std::get<link::LinkError>(bad).error == link::ParseError::Schema);
}

TEST_CASE("a page that has loaded gets the state and the whole log, then only what is new") {
    int news = 0;
    UiLink ui([&] { ++news; });
    ui.say("Spyglass started", kWall);
    CHECK(ui.take(true).empty());
    CHECK(news == 0);
    ui.received("ready");
    auto got = ui.take(true);
    REQUIRE(got.size() == 1);
    CHECK(json::parse(got[0]) ==
          json{{"v", 2},
               {"type", "uiLog"},
               {"fresh", true},
               {"lines", {{{"at", 1'700'000'000'123}, {"text", "Spyglass started"}}}}});
    CHECK(ui.take(true).empty());
    ui.say("camera released", kWall);
    CHECK(news == 1);
    got = ui.take(true);
    CHECK(json::parse(got.at(0)).at("lines").size() == 1);
    CHECK_FALSE(json::parse(got.at(0)).at("fresh").get<bool>());
    ui.received("ready");  // It loaded again.
    CHECK(json::parse(ui.take(true).at(0)).at("lines").size() == 2);
}

TEST_CASE("the window gets only the newest state") {
    Controller c = shownIn(connected());
    UiLink ui([] {});
    ui.received("ready");
    ui.take(true);
    ui.send(*c.uiState(kT0));
    c.received(chooses(1, "autozoom wide"), kT0);
    ui.send(*c.uiState(kT0 + 1s));
    const auto got = ui.take(true);
    REQUIRE(got.size() == 1);
    CHECK(json::parse(got[0]).at("seq") == 1);
    ui.received("ready");
    CHECK(json::parse(ui.take(true).at(0)).at("type") == "uiState");
}

TEST_CASE("a minimised window gets its log when it shows again") {
    UiLink ui([] {});
    ui.received("ready");
    ui.take(true);
    CHECK(ui.shown());
    CHECK(ui.take(false).empty());
    CHECK_FALSE(ui.shown());
    for (int i = 0; i < 600; ++i) ui.say(std::to_string(i), kWall);
    const auto lines = json::parse(ui.take(true).at(0)).at("lines");
    CHECK(lines.size() == UiLink::kMostLines);
    CHECK(lines.back().at("text") == "599");
}

TEST_CASE("the page's requests go to the loop in order, once") {
    UiLink ui([] {});
    ui.received("ready");
    ui.received("a");
    ui.received("b");
    CHECK(ui.requests() == Lines{"a", "b"});
    CHECK(ui.requests().empty());
}

TEST_CASE("the window is told the heights and routes of the aircraft nearby") {
    Controller c = shownIn(holding());
    CHECK_FALSE(c.routesWanted());
    c.received(nearbyAre({{.aircraftType = "A320", .altM = 213, .callsign = "EIN15K", .rangeM = 1852},
                          {.aircraftType = "B738", .callsign = "RYR1", .rangeM = 3704}}));
    CHECK(c.routesWanted());
    const vatsim::Plan filed{.origin = "EGLL", .destination = "LOCAL", .aircraftType = "A20N"};
    const auto s = c.uiState(
        kT0 + 1s, [&](const std::string& callsign) { return callsign == "EIN15K" ? &filed : nullptr; });
    REQUIRE(s->nearby.size() == 2);
    CHECK(s->nearby[0].altitudeFt == 700);
    CHECK(s->nearby[0].origin == "EGLL");
    CHECK_FALSE(s->nearby[0].destination);
    CHECK(s->nearby[0].aircraftType == "A20N");
    CHECK(s->nearby[1].altitudeFt == 0);
    CHECK(s->nearby[1].aircraftType == "B738");
}

TEST_CASE("the window is told why the sim took the camera back, until it is held again") {
    Controller c = shownIn(following("BAW31A"));
    CHECK_FALSE(stateNow(c).lost);
    c.received(report(protocol::CameraHold::LOST, 1, sentSeq(c, kT0)), kT0);
    CHECK(stateNow(c, kT0 + 2s).lost == "you changed view in X-Plane");
    c.received(chooses(1, "acquire"), kT0 + 2s);
    CHECK_FALSE(stateNow(c, kT0 + 3s).lost);
}

TEST_CASE("the window's colours are the system's until chosen, and are kept between runs") {
    Controller c = shownIn(connected());
    CHECK(stateNow(c).theme == protocol::UiTheme::SYSTEM);
    auto dark = chooses(1, std::nullopt);
    dark.theme = protocol::UiTheme::DARK;
    CHECK(c.received(dark, kT0).empty());
    CHECK(stateNow(c, kT0 + 2s).theme == protocol::UiTheme::DARK);
    c.received(chooses(2, "release"), kT0);
    CHECK(c.themeSetting() == "dark");
    Controller next = connected();
    next.restoreTheme(c.themeSetting());
    CHECK(next.themeSetting() == "dark");
    next.restoreTheme("pink");
    CHECK(next.themeSetting() == "dark");
}
