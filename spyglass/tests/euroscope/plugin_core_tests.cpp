// The EuroScope plugin's logic: commands and Ctrl+clicks become requests by id (ADR 0013, issue #36).
#include <doctest/doctest.h>

#include <cmath>
#include <sstream>
#include <tuple>

#include "spyglass/console/parse.h"
#include "spyglass/euroscope/plugin_core.h"

using namespace spyglass;
using namespace std::chrono_literals;
using euroscope::Clock;
using euroscope::PluginCore;
using Lines = std::vector<std::string>;

namespace {

constexpr std::int64_t kLoadMs = 1765900000000;
const Clock::time_point kT0 = Clock::time_point{} + 1h;

protocol::EsStatus status(std::int64_t answeredId, std::optional<std::string> following = std::nullopt,
                          std::int64_t messageId = 1, Lines lines = {},
                          std::optional<protocol::EsCamera> camera = std::nullopt,
                          std::optional<std::vector<protocol::EsSavedView>> views = std::nullopt) {
    return {.answeredId = answeredId,
            .camera = camera,
            .following = std::move(following),
            .lines = std::move(lines),
            .messageId = messageId,
            .seq = 0,
            .type = protocol::EsStatusType::ES_STATUS,
            .v = 2,
            .views = std::move(views)};
}

// A core that has heard the app once, following `following`.
PluginCore heard(std::optional<std::string> following = std::nullopt) {
    PluginCore core(kLoadMs);
    core.received(status(0, std::move(following)), kT0);
    core.outgoing(kT0);
    return core;
}

// A Ctrl+click (or a plain one) on `callsign`, as EuroScope selects it.
Lines click(PluginCore& core, const char* callsign, bool ctrl = true) {
    core.leftPressed(ctrl);
    core.leftReleased();
    return core.selected(std::string(callsign));
}

// Where a position request moves the camera, to compare in one check.
using Position = std::tuple<std::optional<double>, std::optional<double>, std::optional<double>>;

protocol::EsCommand sent(PluginCore& core) { return core.outgoing(kT0).value().request.value(); }

}  // namespace

// --- Typed commands

TEST_CASE("a line that isn't .spyglass isn't the plugin's") {
    PluginCore core(kLoadMs);
    CHECK_FALSE(core.command(".contact EGKK_TWR", kT0).has_value());
}

TEST_CASE("a word that only starts with .spyglass isn't the plugin's") {
    PluginCore core(kLoadMs);
    CHECK_FALSE(core.command(".spyglasses on", kT0).has_value());
}

TEST_CASE(".spyglass track asks the app to track the aircraft") {
    PluginCore core = heard();
    core.command(".spyglass track baw31a", kT0);
    CHECK(sent(core).callsign == "BAW31A");
}

TEST_CASE(".spyglass is read in any case") {
    PluginCore core = heard();
    core.command(".SpyGlass acquire", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::ACQUIRE);
}

TEST_CASE(".spyglass release asks the app to release the camera") {
    PluginCore core = heard();
    core.command(".spyglass release", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::RELEASE);
}

TEST_CASE(".spyglass none asks the app to follow nothing") {
    PluginCore core = heard();
    core.command(".spyglass none", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::NONE);
}

TEST_CASE("a request says nothing at once while the app is heard") {
    PluginCore core = heard();
    CHECK(core.command(".spyglass none", kT0) == Lines{});
}

TEST_CASE("a request while the app isn't heard says it waits") {
    PluginCore core(kLoadMs);
    CHECK(core.command(".spyglass none", kT0) ==
          Lines{"Spyglass isn't running: the request waits until it is"});
}

TEST_CASE(".spyglass alone shows the usage") {
    PluginCore core(kLoadMs);
    CHECK(core.command(".spyglass", kT0) == Lines{euroscope::usage(console::ClickKey::Ctrl)});
}

TEST_CASE(".spyglass autozoom asks the app for that setting") {
    PluginCore core = heard();
    core.command(".spyglass autozoom spotter", kT0);
    CHECK(sent(core).autoZoom == protocol::EsAutoZoom::SPOTTER);
}

TEST_CASE(".spyglass autozoom off asks the app to stop auto-zoom") {
    PluginCore core = heard();
    core.command(".spyglass autozoom off", kT0);
    CHECK(sent(core).autoZoom == protocol::EsAutoZoom::OFF);
}

TEST_CASE(".spyglass autozoom wide asks the app to start auto-zoom") {
    PluginCore core = heard();
    core.command(".spyglass autozoom wide", kT0);
    CHECK(sent(core).autoZoom == protocol::EsAutoZoom::ON);
}

TEST_CASE(".spyglass cinematic asks the app to swing the camera or not") {
    PluginCore core = heard();
    core.command(".spyglass cinematic off", kT0);
    const auto request = sent(core);
    CHECK(request.kind == protocol::EsRequestKind::CINEMATIC);
    CHECK(request.cinematic == false);
    CHECK_FALSE(request.panDegPerSecond);
}

TEST_CASE(".spyglass ui asks the app to open its window or close it") {
    PluginCore core = heard();
    core.command(".spyglass ui on", kT0);
    const auto request = sent(core);
    CHECK(request.kind == protocol::EsRequestKind::UI);
    CHECK(request.ui == true);
}

TEST_CASE(".spyglass voice asks the app to follow whoever transmits, or not") {
    PluginCore core = heard();
    core.command(".spyglass voice on", kT0);
    const auto request = sent(core);
    CHECK(request.kind == protocol::EsRequestKind::VOICE);
    CHECK(request.voice == true);
    CHECK_FALSE(request.voiceStaySeconds);
    core.command(".spyglass voice 8", kT0);
    CHECK(sent(core).voiceStaySeconds == 8);
}

TEST_CASE(".spyglass range passes on the distance") {
    PluginCore core = heard();
    core.command(".spyglass range 10", kT0);
    const auto request = sent(core);
    CHECK(request.kind == protocol::EsRequestKind::RANGE);
    CHECK(request.rangeNm == 10);
}

TEST_CASE(".spyglass cinematic passes on a speed") {
    PluginCore core = heard();
    core.command(".spyglass cinematic 60", kT0);
    const auto request = sent(core);
    CHECK(request.cinematic == true);
    CHECK(request.panDegPerSecond == 60);
}

TEST_CASE(".spyglass position asks the app to move the camera there") {
    PluginCore core = heard();
    core.command(".spyglass position 51.15 -0.19 120", kT0);
    const auto asked = sent(core);
    CHECK(Position{asked.latDeg, asked.lonDeg, asked.altM} == Position{51.15, -0.19, 120.0});
}

TEST_CASE(".spyglass position without an altitude keeps the camera's") {
    PluginCore core = heard();
    core.command(".spyglass position 51.15 -0.19", kT0);
    CHECK_FALSE(sent(core).altM.has_value());
}

TEST_CASE(".spyglass reset asks the app to centre the aircraft again") {
    PluginCore core = heard();
    core.command(".spyglass reset", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::RESET);
}

TEST_CASE(".spyglass status asks the app for its status") {
    PluginCore core = heard();
    core.command(".spyglass status", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::STATUS);
}

TEST_CASE(".spyglass position save asks the app to save the view") {
    PluginCore core = heard();
    core.command(".spyglass position save egcc Tower", kT0);
    const auto asked = sent(core);
    CHECK(std::tuple(asked.kind, asked.icao, asked.view) == std::tuple(protocol::EsRequestKind::POSITION_SAVE,
                                                                       std::optional<std::string>("EGCC"),
                                                                       std::optional<std::string>("tower")));
}

TEST_CASE(".spyglass position load without an ICAO leaves the airport to the app") {
    PluginCore core = heard();
    core.command(".spyglass position load tower", kT0);
    CHECK_FALSE(sent(core).icao.has_value());
}

TEST_CASE(".spyglass position load asks the app to move to the view") {
    PluginCore core = heard();
    core.command(".spyglass position load tower", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::POSITION_LOAD);
}

TEST_CASE(".spyglass position default asks the app to mark the view") {
    PluginCore core = heard();
    core.command(".spyglass position default tower", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::POSITION_DEFAULT);
}

TEST_CASE(".spyglass position rename asks the app to rename the view") {
    PluginCore core = heard();
    core.command(".spyglass pos rename egcc tower cab", kT0);
    const auto asked = sent(core);
    CHECK(asked.kind == protocol::EsRequestKind::POSITION_RENAME);
    CHECK(asked.icao == "EGCC");
    CHECK(asked.view == "tower");
    CHECK(asked.newName == "cab");
}

TEST_CASE(".spyglass position delete asks the app to remove the view") {
    PluginCore core = heard();
    core.command(".spyglass position delete tower", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::POSITION_DELETE);
}

TEST_CASE(".spyglass position list asks the app for the airport's views") {
    PluginCore core = heard();
    core.command(".spyglass position list EDDF", kT0);
    CHECK(sent(core).icao == "EDDF");
}

TEST_CASE(".spyglass acquire with a view asks for it") {
    PluginCore core = heard();
    core.command(".spyglass acquire tower", kT0);
    CHECK(sent(core).view == "tower");
}

TEST_CASE(".spyglass acquire alone names no view") {
    PluginCore core = heard();
    core.command(".spyglass acquire", kT0);
    CHECK_FALSE(sent(core).view.has_value());
}

TEST_CASE("a command typed in the Spyglass tab needs no .spyglass") {
    PluginCore core = heard();
    core.typedInTab("track BAW31A", kT0);
    CHECK(sent(core).callsign == "BAW31A");
}

TEST_CASE("a command typed in the Spyglass tab may still start with .spyglass") {
    PluginCore core = heard();
    core.typedInTab(".spyglass position load tower", kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::POSITION_LOAD);
}

TEST_CASE("a line in the Spyglass tab that isn't a command says so") {
    PluginCore core = heard();
    CHECK(core.typedInTab("hello", kT0) == Lines{"Spyglass: unknown command 'hello': type help"});
}

TEST_CASE("help in the Spyglass tab lists the commands") {
    PluginCore core = heard();
    CHECK(core.typedInTab("help", kT0) == core.command(".spyglass help", kT0));
}

TEST_CASE(".spyglass help lists the commands EuroScope takes") {
    PluginCore core(kLoadMs);
    Lines expected{
        "Spyglass: type .spyglass and one of these (in the Spyglass tab, the command alone), or Ctrl+click "
        "an "
        "aircraft to follow it"};
    std::istringstream help(console::helpText(console::Front::EuroScope));
    for (std::string line; std::getline(help, line);) expected.push_back(line);
    CHECK(core.command(".spyglass help", kT0) == expected);
}

TEST_CASE(".spyglass help asks the app nothing") {
    PluginCore core(kLoadMs);
    core.command(".spyglass help", kT0);
    CHECK_FALSE(core.outgoing(kT0).value().request.has_value());
}

TEST_CASE(".spyglass quit says only the console quits") {
    PluginCore core(kLoadMs);
    CHECK(core.command(".spyglass quit", kT0) == Lines{euroscope::kQuitInConsole});
}

TEST_CASE(".spyglass quit asks the app nothing") {
    PluginCore core(kLoadMs);
    core.command(".spyglass quit", kT0);
    CHECK_FALSE(core.outgoing(kT0).value().request.has_value());
}

TEST_CASE("phone from EuroScope says where it works, and asks the app nothing") {
    PluginCore core(kLoadMs);
    CHECK(core.command(".spyglass phone on", kT0) == Lines{euroscope::kPhoneInSpyglass});
    CHECK_FALSE(core.outgoing(kT0).value().request.has_value());
}

TEST_CASE("sharing views from EuroScope says where it works, and asks the app nothing") {
    for (const char* typed : {".spyglass position export EGLL", ".spyglass position import C:\\v.zip"}) {
        CAPTURE(typed);
        PluginCore core(kLoadMs);
        CHECK(core.command(typed, kT0) == Lines{euroscope::kShareInConsole});
        CHECK_FALSE(core.outgoing(kT0).value().request.has_value());
    }
}

TEST_CASE("a track without a callsign shows the console's usage") {
    PluginCore core(kLoadMs);
    CHECK(core.command(".spyglass track", kT0).value().front() == "Spyglass: usage: track <callsign>");
}

// --- Ctrl+click

TEST_CASE("Ctrl+click on an aircraft asks the app to track it") {
    PluginCore core = heard();
    click(core, "BAW31A");
    CHECK(sent(core).callsign == "BAW31A");
}

TEST_CASE("Ctrl+click on the aircraft followed asks the app to follow nothing") {
    PluginCore core = heard("BAW31A");
    click(core, "BAW31A");
    CHECK(sent(core).kind == protocol::EsRequestKind::NONE);
}

TEST_CASE("Ctrl+click matches the aircraft followed whatever the callsign's case") {
    PluginCore core = heard("BAW31A");
    click(core, "baw31a");
    CHECK(sent(core).kind == protocol::EsRequestKind::NONE);
}

TEST_CASE("Ctrl+click on another aircraft than the one followed switches to it") {
    PluginCore core = heard("BAW31A");
    click(core, "EZY41PR");
    CHECK(sent(core).callsign == "EZY41PR");
}

TEST_CASE("a plain click asks nothing") {
    PluginCore core = heard();
    click(core, "BAW31A", false);
    CHECK_FALSE(core.outgoing(kT0 + euroscope::kRequestResend).value().request.has_value());
}

TEST_CASE("a Ctrl+click isn't read before the button comes up") {
    PluginCore core = heard();
    core.leftPressed(true);
    core.selected(std::string("BAW31A"));
    CHECK_FALSE(core.outgoing(kT0 + euroscope::kRequestResend).value().request.has_value());
}

TEST_CASE("a Ctrl+click reads the selection after the release, not before") {
    PluginCore core = heard();
    core.leftPressed(true);
    core.selected(std::string("BAW31A"));
    core.leftReleased();
    core.selected(std::string("EZY41PR"));
    CHECK(sent(core).callsign == "EZY41PR");
}

TEST_CASE("a Ctrl+click is read once") {
    PluginCore core = heard("BAW31A");
    click(core, "EZY41PR");
    core.received(status(kLoadMs + 1, "EZY41PR"), kT0);
    core.selected(std::string("EZY41PR"));
    CHECK_FALSE(core.outgoing(kT0 + euroscope::kRequestResend).value().request.has_value());
}

TEST_CASE("a plain press cancels a Ctrl+click not yet read") {
    PluginCore core = heard();
    core.leftPressed(true);
    core.leftReleased();
    core.leftPressed(false);
    core.leftReleased();
    core.selected(std::string("BAW31A"));
    CHECK_FALSE(core.outgoing(kT0 + euroscope::kRequestResend).value().request.has_value());
}

TEST_CASE("a Ctrl+click with no aircraft selected says so") {
    PluginCore core = heard();
    core.leftPressed(true);
    core.leftReleased();
    CHECK(core.selected(std::nullopt) == Lines{"Spyglass: no aircraft selected to follow"});
}

TEST_CASE("a Ctrl+click on a callsign Spyglass can't read says so") {
    PluginCore core = heard();
    CHECK(click(core, "BAW*31") == Lines{"[ESP-CALLSIGN] Spyglass can't follow \"BAW*31\": not a callsign"});
}

// --- The snapshot

TEST_CASE("before any request the snapshot carries none") {
    PluginCore core(kLoadMs);
    CHECK_FALSE(core.outgoing(kT0).value().request.has_value());
}

TEST_CASE("the first request's id is above the load time") {
    PluginCore core = heard();
    core.command(".spyglass none", kT0);
    CHECK(core.outgoing(kT0).value().requestId == kLoadMs + 1);
}

TEST_CASE("each request raises the id") {
    PluginCore core = heard();
    core.command(".spyglass none", kT0);
    core.command(".spyglass acquire", kT0);
    CHECK(core.outgoing(kT0).value().requestId == kLoadMs + 2);
}

TEST_CASE("a new request is sent at once") {
    PluginCore core = heard();
    core.command(".spyglass none", kT0);
    CHECK(core.outgoing(kT0 + 1ms).has_value());
}

TEST_CASE("an unchanged snapshot is not sent again within a second") {
    PluginCore core = heard();
    CHECK_FALSE(core.outgoing(kT0 + euroscope::kRequestResend - 1ms).has_value());
}

TEST_CASE("an unchanged snapshot is sent again after a second") {
    PluginCore core = heard();
    CHECK(core.outgoing(kT0 + euroscope::kRequestResend).has_value());
}

TEST_CASE("the request is resent until the app answers it") {
    PluginCore core = heard();
    core.command(".spyglass none", kT0);
    core.outgoing(kT0);
    CHECK(core.outgoing(kT0 + euroscope::kRequestResend).value().request.has_value());
}

TEST_CASE("an answered request is no longer sent") {
    PluginCore core = heard();
    core.command(".spyglass none", kT0);
    core.received(status(kLoadMs + 1), kT0);
    CHECK_FALSE(core.outgoing(kT0 + euroscope::kRequestResend).value().request.has_value());
}

TEST_CASE("an answer to an older request leaves the newer one to send") {
    PluginCore core = heard();
    core.command(".spyglass none", kT0);
    core.command(".spyglass acquire", kT0);
    core.received(status(kLoadMs + 1), kT0);
    CHECK(sent(core).kind == protocol::EsRequestKind::ACQUIRE);
}

// --- Statuses from the app

TEST_CASE("a status's lines are shown") {
    PluginCore core = heard();
    CHECK(core.received(status(0, std::nullopt, 2, {"camera released"}), kT0) == Lines{"camera released"});
}

TEST_CASE("a status resent with the same message id shows nothing again") {
    PluginCore core = heard();
    core.received(status(0, std::nullopt, 2, {"camera released"}), kT0);
    CHECK(core.received(status(0, std::nullopt, 2, {"camera released"}), kT0) == Lines{});
}

TEST_CASE("the first status after loading says only that Spyglass is connected") {
    PluginCore core(kLoadMs);
    CHECK(core.received(status(0, std::nullopt, 2, {"camera released"}), kT0) ==
          Lines{"connected to Spyglass"});
}

TEST_CASE("a status after the app went quiet says Spyglass is connected again") {
    PluginCore core = heard();
    core.tick(kT0 + euroscope::kAppSilence + 1ms);
    CHECK(core.received(status(0), kT0 + euroscope::kAppSilence + 2ms) == Lines{"connected to Spyglass"});
}

TEST_CASE("the app going quiet is said once") {
    PluginCore core = heard();
    core.tick(kT0 + euroscope::kAppSilence + 1ms);
    CHECK(core.tick(kT0 + euroscope::kAppSilence + 2ms) == Lines{});
}

TEST_CASE("the app going quiet is said") {
    PluginCore core = heard();
    CHECK(core.tick(kT0 + euroscope::kAppSilence + 1ms) == Lines{"Spyglass stopped answering"});
}

TEST_CASE("an app quiet for less than the limit is still connected") {
    PluginCore core = heard();
    CHECK(core.tick(kT0 + euroscope::kAppSilence) == Lines{});
}

TEST_CASE("an app never heard isn't said to stop answering") {
    PluginCore core(kLoadMs);
    CHECK(core.tick(kT0) == Lines{});
}

TEST_CASE("a request once the app went quiet says it waits") {
    PluginCore core = heard();
    CHECK(core.command(".spyglass none", kT0 + euroscope::kAppSilence + 1ms) ==
          Lines{"Spyglass isn't running: the request waits until it is"});
}

// --- EuroScope pausing

TEST_CASE("the app isn't started before it has had time to answer") {
    PluginCore core(kLoadMs);
    core.startApp(kT0);
    CHECK_FALSE(core.startApp(kT0 + euroscope::kStartAppAfter - 1ms));
}

TEST_CASE("an app never heard is started") {
    PluginCore core(kLoadMs);
    core.startApp(kT0);
    CHECK(core.startApp(kT0 + euroscope::kStartAppAfter));
}

TEST_CASE("the app is started once") {
    PluginCore core(kLoadMs);
    core.startApp(kT0);
    core.startApp(kT0 + euroscope::kStartAppAfter);
    CHECK_FALSE(core.startApp(kT0 + 1min));
}

TEST_CASE("an app already heard isn't started") {
    PluginCore core(kLoadMs);
    core.startApp(kT0);
    core.received(status(0), kT0 + 1s);
    CHECK_FALSE(core.startApp(kT0 + euroscope::kStartAppAfter));
}

TEST_CASE("an app closed after it was heard isn't started again") {
    PluginCore core = heard();
    core.startApp(kT0);
    CHECK_FALSE(core.startApp(kT0 + 1min));
}

TEST_CASE("the first timer tick is no stall") {
    euroscope::StallWatch watch;
    CHECK_FALSE(watch.tick(kT0).has_value());
}

TEST_CASE("a gap up to the stall limit is no stall") {
    euroscope::StallWatch watch;
    watch.tick(kT0);
    CHECK_FALSE(watch.tick(kT0 + euroscope::kStallAfter).has_value());
}

TEST_CASE("a gap over the stall limit is a stall of that length") {
    euroscope::StallWatch watch;
    watch.tick(kT0);
    CHECK(watch.tick(kT0 + 4100ms) == std::optional<Clock::duration>(4100ms));
}

TEST_CASE("a stall is measured from the tick before it") {
    euroscope::StallWatch watch;
    watch.tick(kT0);
    watch.tick(kT0 + 1s);
    CHECK(watch.tick(kT0 + 4s) == std::optional<Clock::duration>(3s));
}

// --- The camera on the radar screen

namespace {

const protocol::EsCamera kCamera{90, 51.154355, -0.183988};

PluginCore withCamera(std::optional<std::string> following = std::nullopt) {
    PluginCore core(kLoadMs);
    core.received(status(0, std::move(following), 1, {}, kCamera), kT0);
    return core;
}

}  // namespace

TEST_CASE("the held camera is marked where it is") {
    CHECK(withCamera().cameraMark(kT0)->latDeg == doctest::Approx(51.154355));
}

TEST_CASE("the mark's line runs along the view's heading") {
    // Heading 90: due east, so the point ahead is at the same latitude, further east.
    const auto mark = *withCamera().cameraMark(kT0);
    CHECK(mark.aheadLonDeg - mark.lonDeg ==
          doctest::Approx(1000 / (111320 * std::cos(51.154355 * 3.14159265 / 180))).epsilon(0.01));
}

TEST_CASE("the mark names the aircraft followed") {
    CHECK(withCamera("BAW31A").cameraMark(kT0)->following == "BAW31A");
}

TEST_CASE("no camera is marked while it isn't held") {
    PluginCore core = heard();
    CHECK_FALSE(core.cameraMark(kT0).has_value());
}

TEST_CASE("no camera is marked once Spyglass stops answering") {
    CHECK_FALSE(withCamera().cameraMark(kT0 + euroscope::kAppSilence + 1ms).has_value());
}

// --- Saved views on the radar screen

namespace {

protocol::EsSavedView savedView(const char* icao, const char* name, bool active = false) {
    return {active, 90, icao, 51.154355, -0.183988, name};
}

PluginCore withViews(std::vector<protocol::EsSavedView> views) {
    PluginCore core(kLoadMs);
    core.received(status(0, std::nullopt, 1, {}, std::nullopt, std::move(views)), kT0);
    return core;
}

}  // namespace

TEST_CASE("a saved view is labelled with its name") {
    CHECK(withViews({savedView("EGKK", "tower")}).viewMarks(kT0).at(0).label == "tower");
}

TEST_CASE("saved views at more than one airport are labelled with their ICAO") {
    CHECK(withViews({savedView("EGKK", "tower"), savedView("EGLL", "apron")}).viewMarks(kT0).at(1).label ==
          "EGLL apron");
}

TEST_CASE("the saved view the camera is at is marked active") {
    CHECK(
        withViews({savedView("EGKK", "park"), savedView("EGKK", "tower", true)}).viewMarks(kT0).at(1).active);
}

TEST_CASE("no saved views are drawn once Spyglass stops answering") {
    CHECK(withViews({savedView("EGKK", "tower")}).viewMarks(kT0 + euroscope::kAppSilence + 1ms).empty());
}

TEST_CASE("a saved view's mark names its airport and view") {
    const auto mark = withViews({savedView("EGKK", "tower")}).viewMarks(kT0).at(0);
    CHECK(std::tie(mark.icao, mark.name) == std::tie("EGKK", "tower"));
}

// --- Ctrl+click on a saved view

namespace {

// A core that has heard the app and seen `selected` selected, before a click.
PluginCore selecting(const char* selected) {
    PluginCore core = heard();
    core.selected(std::string(selected));
    return core;
}

}  // namespace

TEST_CASE("Ctrl+click on a saved view asks the app to load it") {
    PluginCore core = selecting("BAW31A");
    core.leftPressed(true);
    core.leftReleased();
    core.clickedOnView("EGKK", "tower");
    core.selected(std::string("BAW31A"));
    const auto command = sent(core);
    CHECK(std::tie(command.kind, command.icao, command.view) ==
          std::make_tuple(protocol::EsRequestKind::POSITION_LOAD, std::optional<std::string>("EGKK"),
                          std::optional<std::string>("tower")));
}

TEST_CASE("a plain click on a saved view asks nothing") {
    PluginCore core = selecting("BAW31A");
    core.leftPressed(false);
    core.leftReleased();
    core.clickedOnView("EGKK", "tower");
    core.selected(std::string("BAW31A"));
    CHECK_FALSE(core.outgoing(kT0 + euroscope::kRequestResend).value().request.has_value());
}

TEST_CASE("a Ctrl+click on a saved view that selects an aircraft follows the aircraft") {
    PluginCore core = selecting("BAW31A");
    core.leftPressed(true);
    core.leftReleased();
    core.clickedOnView("EGKK", "tower");
    core.selected(std::string("EZY41PR"));
    CHECK(sent(core).callsign == "EZY41PR");
}

TEST_CASE("an aircraft under a saved view's mark is followed, not the one selected") {
    PluginCore core = selecting("BAW31A");
    core.leftPressed(true);
    core.leftReleased();
    core.clickedOnAircraft("EZY41PR");
    core.selected(std::string("BAW31A"));
    CHECK(sent(core).callsign == "EZY41PR");
}

TEST_CASE("a saved view clicked is forgotten by the next press") {
    PluginCore core = selecting("BAW31A");
    core.leftPressed(true);
    core.clickedOnView("EGKK", "tower");
    core.leftPressed(true);
    core.leftReleased();
    core.selected(std::string("BAW31A"));
    CHECK(sent(core).kind == protocol::EsRequestKind::TRACK);
}

// --- Hiding what is drawn on the radar screen

namespace {

// A core with a held camera and a saved view to draw.
PluginCore drawing() {
    PluginCore core(kLoadMs);
    core.received(status(0, std::nullopt, 1, {}, kCamera, {{savedView("EGKK", "tower")}}), kT0);
    core.outgoing(kT0);
    return core;
}

}  // namespace

TEST_CASE(".spyglass radar off hides the camera and the saved views") {
    PluginCore core = drawing();
    CHECK(core.command(".spyglass radar off", kT0) == Lines{euroscope::radarOff(console::ClickKey::Ctrl)});
    CHECK_FALSE(core.cameraMark(kT0).has_value());
    CHECK(core.viewMarks(kT0).empty());
}

TEST_CASE("radar on, in the Spyglass tab, draws them again") {
    PluginCore core = drawing();
    core.typedInTab("radar off", kT0);
    CHECK(core.typedInTab("radar on", kT0) == Lines{euroscope::kRadarOn});
    CHECK(core.cameraMark(kT0).has_value());
    CHECK(core.viewMarks(kT0).size() == 1);
}

TEST_CASE("radar off is the plugin's own: the app is asked nothing, and needn't run") {
    PluginCore core(kLoadMs);
    CHECK(core.command(".spyglass radar off", kT0) == Lines{euroscope::radarOff(console::ClickKey::Ctrl)});
    CHECK_FALSE(core.outgoing(kT0).value().request.has_value());
}

TEST_CASE("a core loaded with the radar screen off draws nothing") {
    PluginCore core(kLoadMs, false);
    core.received(status(0, std::nullopt, 1, {}, kCamera), kT0);
    CHECK_FALSE(core.cameraMark(kT0).has_value());
}

TEST_CASE("Ctrl+click still follows an aircraft with the radar screen off") {
    PluginCore core = drawing();
    core.command(".spyglass radar off", kT0);
    click(core, "BAW31A");
    CHECK(sent(core).callsign == "BAW31A");
}

TEST_CASE("Ctrl is the click key until another is set") {
    CHECK(PluginCore(kLoadMs).clickKey() == console::ClickKey::Ctrl);
}

TEST_CASE(".spyglass click sets the click key, and the app is asked nothing") {
    PluginCore core(kLoadMs);
    CHECK(core.command(".spyglass click alt", kT0) ==
          Lines{"click Alt: Alt+click an aircraft to follow it, and again to stop"});
    CHECK(core.clickKey() == console::ClickKey::Alt);
    CHECK_FALSE(core.outgoing(kT0).value().request.has_value());
}

TEST_CASE("click works in the Spyglass tab") {
    PluginCore core(kLoadMs);
    core.typedInTab("click shift", kT0);
    CHECK(core.clickKey() == console::ClickKey::Shift);
}

TEST_CASE("an unknown click key changes nothing") {
    PluginCore core(kLoadMs, true, console::ClickKey::Alt);
    CHECK(core.command(".spyglass click space", kT0) == Lines{"Spyglass: usage: click ctrl|alt|shift"});
    CHECK(core.clickKey() == console::ClickKey::Alt);
}

TEST_CASE("what the plugin says names the click key kept from the last session") {
    PluginCore core(kLoadMs, true, console::ClickKey::Alt);
    for (const char* line : {".spyglass", ".spyglass help", ".spyglass radar off"}) {
        CAPTURE(line);
        const std::string said = core.command(line, kT0).value().front();
        CHECK(said.find("Alt+click") != std::string::npos);
        CHECK(said.find("Ctrl") == std::string::npos);
    }
}

// --- The followed aircraft's flight plan, for the label (ADR 0015)

TEST_CASE(".spyglass label on asks the app for the label") {
    PluginCore core = heard();
    core.command(".spyglass label on", kT0);
    const auto command = sent(core);
    CHECK(command.kind == protocol::EsRequestKind::LABEL);
    CHECK(command.label == protocol::EsLabel::ON);
}

TEST_CASE("the followed aircraft's flight plan is sent at once") {
    PluginCore core = heard("THY1995");
    core.flightPlan(euroscope::FlightPlan{"LTFM", "EGCC", "B38M"});
    const auto flight = core.outgoing(kT0).value().flight.value();
    CHECK(flight.callsign == "THY1995");
    CHECK(flight.origin == "LTFM");
    CHECK(flight.destination == "EGCC");
    CHECK(flight.aircraftType == "B38M");
}

TEST_CASE("an unchanged flight plan waits for the next snapshot") {
    PluginCore core = heard("THY1995");
    core.flightPlan(euroscope::FlightPlan{"LTFM", "EGCC", "B38M"});
    core.outgoing(kT0);
    core.flightPlan(euroscope::FlightPlan{"LTFM", "EGCC", "B38M"});
    CHECK_FALSE(core.outgoing(kT0).has_value());
}

TEST_CASE("a flight plan is left out while nothing is followed") {
    PluginCore core = heard();
    core.flightPlan(euroscope::FlightPlan{"LTFM", "EGCC", "B38M"});
    CHECK_FALSE(core.outgoing(kT0 + 1s).value().flight.has_value());
}

TEST_CASE("what isn't a code in a flight plan is left out") {
    PluginCore core = heard("THY1995");
    core.flightPlan(euroscope::FlightPlan{"", "EG-C", "B38M/M"});
    const auto flight = core.outgoing(kT0).value().flight.value();
    CHECK_FALSE(flight.origin.has_value());
    CHECK_FALSE(flight.destination.has_value());
    CHECK_FALSE(flight.aircraftType.has_value());
}

TEST_CASE(".spyglass label radar asks the app for the radar style") {
    PluginCore core = heard();
    core.command(".spyglass label radar", kT0);
    CHECK(sent(core).label == protocol::EsLabel::RADAR);
    core.command(".spyglass labels card", kT0);
    CHECK(sent(core).label == protocol::EsLabel::CARD);
}

TEST_CASE("the flight plan's wake category is sent, and a change of it alone") {
    PluginCore core = heard("THY1995");
    core.flightPlan(euroscope::FlightPlan{"LTFM", "EGCC", "B38M", "?"});
    CHECK_FALSE(core.outgoing(kT0).value().flight.value().wake.has_value());
    core.flightPlan(euroscope::FlightPlan{"LTFM", "EGCC", "B38M", "M"});
    CHECK(core.outgoing(kT0).value().flight.value().wake == "M");
}

// --- Who transmits, overheard from RDF (ADR 0023 rule 9)

TEST_CASE("every snapshot says which process EuroScope is") {
    PluginCore core(kLoadMs, true, console::ClickKey::Ctrl, 4242);
    CHECK(core.outgoing(kT0).value().processId == 4242);
    CHECK(core.outgoing(kT0 + 2s).value().processId == 4242);
}

TEST_CASE("who transmits goes to the app at once, only while RDF is loaded") {
    PluginCore core = heard();
    CHECK_FALSE(core.outgoing(kT0 + 2s).value().transmitting);
    core.rdfLoaded(true);
    CHECK(core.outgoing(kT0).value().transmitting == std::vector<std::string>{});
    core.rdfLoaded(true);
    CHECK_FALSE(core.outgoing(kT0));
    core.transmitting("BAW1:EZY2");
    CHECK(core.outgoing(kT0).value().transmitting == std::vector<std::string>{"BAW1", "EZY2"});
    core.transmitting("BAW1:EZY2");
    CHECK_FALSE(core.outgoing(kT0));
    core.transmitting("");
    CHECK(core.outgoing(kT0).value().transmitting == std::vector<std::string>{});
    core.rdfLoaded(false);
    CHECK_FALSE(core.outgoing(kT0).value().transmitting);
}

TEST_CASE("only aircraft count among those who transmit, each once") {
    PluginCore core = heard();
    core.transmitting("EGLL_TWR:baw1:BAW1::G-ABCD:TOOLONGTOBEACALLSIGN");
    CHECK(core.outgoing(kT0).value().transmitting == std::vector<std::string>{"BAW1", "GABCD"});
    std::string many;
    for (int i = 0; i < 30; ++i) many += "BAW" + std::to_string(i) + ":";
    core.transmitting(many);
    CHECK(core.outgoing(kT0).value().transmitting->size() == 16);
}
