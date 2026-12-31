// The app's side of the browser extension's link: selections in, status out (ADR 0014).
#include <doctest/doctest.h>

#include "../support/app_fixtures.h"
#include "spyglass/app/controller.h"

using namespace spyglass;
using namespace spyglass::testing;
using app::Clock;
using app::Controller;

namespace {

protocol::BrowserSelection selects(std::optional<std::string> callsign,
                                   protocol::BrowserReader reader = protocol::BrowserReader::OK) {
    return {.callsign = std::move(callsign),
            .reader = reader,
            .seq = 0,
            .site = "VATSIM Radar",
            .type = protocol::BrowserSelectionType::BROWSER_SELECTION,
            .v = 2};
}

protocol::BrowserSelection cantRead() { return selects(std::nullopt, protocol::BrowserReader::BROKEN); }

std::optional<std::string> sentTarget(Controller& c, Clock::time_point now = kT0) {
    return c.outgoing(now).value().target;
}

// Holding the camera and following BAW31A, which the browser chose, with the sim tracking it.
Controller tracking(protocol::TargetState state = protocol::TargetState::TRACKING) {
    Controller c = holding();
    c.received(selects("BAW31A"), kT0);
    const auto seq = sentSeq(c, kT0);
    c.received(report(protocol::CameraHold::HELD, 1, seq, target("BAW31A", state, 2300)), kT0);
    return c;
}

protocol::BrowserRequest asks(std::optional<protocol::EsAutoZoom> zoom,
                              std::optional<protocol::BrowserLabel> label) {
    return {.autoZoom = zoom,
            .hold = std::nullopt,
            .label = label,
            .load = std::nullopt,
            .save = std::nullopt,
            .seq = 0,
            .type = protocol::BrowserRequestType::BROWSER_REQUEST,
            .v = 2};
}

protocol::BrowserRequest asksHold(bool hold) {
    auto r = asks(std::nullopt, std::nullopt);
    r.hold = hold;
    return r;
}

protocol::BrowserRequest asksLoad(const char* icao, const char* name) {
    auto r = asks(std::nullopt, std::nullopt);
    r.load = protocol::BrowserView{icao, name};
    return r;
}

protocol::BrowserRequest asksSave(const char* icao, const char* name) {
    auto r = asks(std::nullopt, std::nullopt);
    r.save = protocol::BrowserView{icao, name};
    return r;
}

std::optional<std::string> reasonNow(Controller& c) { return c.browserStatus(kT0 + 1s).value().reason; }

}  // namespace

// --- Selections

TEST_CASE("an aircraft selected in the browser is followed") {
    Controller c = holding();
    c.received(selects("BAW31A"), kT0);
    CHECK(sentTarget(c) == "BAW31A");
}

TEST_CASE("the browser's selection is shown in the console") {
    Controller c = connected();
    CHECK(c.received(selects("BAW31A"), kT0) == Lines{"Browser extension connected", "Browser: track BAW31A",
                                                      "will follow BAW31A once the camera is held"});
}

TEST_CASE("another aircraft selected in the browser is followed instead") {
    Controller c = holding();
    c.received(selects("BAW31A"), kT0);
    c.received(selects("EZY41PR"), kT0);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("a selection resent unchanged doesn't undo a later track") {
    Controller c = holding();
    c.received(selects("BAW31A"), kT0);
    c.command(trackCmd("EZY41PR"), kT0);
    c.received(selects("BAW31A"), kT0 + 1s);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("a panel closed in the browser stops following its aircraft") {
    Controller c = tracking();
    c.received(selects(std::nullopt), kT0);
    CHECK_FALSE(sentTarget(c).has_value());
}

TEST_CASE("a panel closed in the browser is shown in the console") {
    Controller c = tracking();
    CHECK(c.received(selects(std::nullopt), kT0) == Lines{"Browser: none: no longer following BAW31A"});
}

TEST_CASE("a panel closed in the browser leaves the console's target") {
    Controller c = tracking();
    c.command(trackCmd("EZY41PR"), kT0);
    c.received(selects(std::nullopt), kT0);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("connecting with nothing selected leaves the console's target") {
    Controller c = holding();
    c.command(trackCmd("EZY41PR"), kT0);
    c.received(selects(std::nullopt), kT0);
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("an aircraft selected again after its panel closed is followed again") {
    Controller c = tracking();
    c.received(selects(std::nullopt), kT0);
    c.received(selects("BAW31A"), kT0);
    CHECK(sentTarget(c) == "BAW31A");
}

TEST_CASE("a browser selection that isn't a callsign is refused") {
    Controller c = holding();
    CHECK(c.received(selects("BAW*31"), kT0).back() ==
          "[APP-BROWSER-CALLSIGN] the browser selected \"BAW*31\", which isn't a callsign");
}

// --- A page that can't be read

TEST_CASE("a page that can't be read leaves the target") {
    Controller c = tracking();
    c.received(cantRead(), kT0);
    CHECK(sentTarget(c, kT0 + 1s) == "BAW31A");
}

TEST_CASE("a page that can't be read is said once") {
    Controller c = tracking();
    c.received(cantRead(), kT0);
    CHECK(c.received(cantRead(), kT0) == Lines{});
}

TEST_CASE("a page that can't be read is named") {
    Controller c = tracking();
    CHECK(c.received(cantRead(), kT0) ==
          Lines{"[APP-BROWSER-READER] the browser extension can't read the aircraft selected on VATSIM "
                "Radar: check that website in the extension's settings"});
}

// --- The browser going away

TEST_CASE("a closed connection takes the browser's target with it") {
    Controller c = tracking();
    c.browserClosed();
    CHECK_FALSE(sentTarget(c).has_value());
}

TEST_CASE("a closed connection is shown with the aircraft no longer followed") {
    Controller c = tracking();
    CHECK(c.browserClosed() == Lines{"Browser extension disconnected: no longer following BAW31A"});
}

TEST_CASE("a closed connection leaves the console's target") {
    Controller c = tracking();
    c.command(trackCmd("EZY41PR"), kT0);
    c.browserClosed();
    CHECK(sentTarget(c) == "EZY41PR");
}

TEST_CASE("a closed connection without a target says nothing") {
    Controller c = connected();
    c.received(selects(std::nullopt), kT0);
    CHECK(c.browserClosed() == Lines{});
}

TEST_CASE("a browser that connects again isn't announced again") {
    Controller c = connected();
    c.received(selects(std::nullopt), kT0);
    c.browserClosed();
    CHECK(c.received(selects(std::nullopt), kT0) == Lines{});
}

TEST_CASE("a connection that closed before any selection says nothing") {
    Controller c = connected();
    CHECK(c.browserClosed() == Lines{});
}

TEST_CASE("a browser quiet for over 3 s takes its target with it") {
    Controller c = tracking();
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), kT0 + app::kBrowserSilence);
    c.tick(kT0 + app::kBrowserSilence + 1ms);
    CHECK_FALSE(sentTarget(c, kT0 + app::kBrowserSilence + 1ms).has_value());
}

TEST_CASE("a browser quiet for 3 s is still connected") {
    Controller c = tracking();
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), kT0 + app::kBrowserSilence);
    c.tick(kT0 + app::kBrowserSilence);
    CHECK(sentTarget(c, kT0 + app::kBrowserSilence) == "BAW31A");
}

TEST_CASE("a browser that connects again has its aircraft followed again") {
    Controller c = tracking();
    c.browserClosed();
    c.received(selects("BAW31A"), kT0);
    CHECK(sentTarget(c) == "BAW31A");
}

// --- Status

TEST_CASE("no status is sent before the browser is heard") {
    Controller c = connected();
    CHECK_FALSE(c.browserStatus(kT0).has_value());
}

TEST_CASE("no status is sent after the browser went away") {
    Controller c = tracking();
    c.browserClosed();
    CHECK_FALSE(c.browserStatus(kT0).has_value());
}

TEST_CASE("the status names the aircraft while the camera follows it") {
    Controller c = tracking();
    CHECK(c.browserStatus(kT0).value().tracking == "BAW31A");
}

TEST_CASE("an unchanged status waits a second") {
    Controller c = tracking();
    c.browserStatus(kT0);
    CHECK_FALSE(c.browserStatus(kT0 + app::kBrowserStatusResend - 1ms).has_value());
}

TEST_CASE("an unchanged status is sent again after a second") {
    Controller c = tracking();
    c.browserStatus(kT0);
    CHECK(c.browserStatus(kT0 + app::kBrowserStatusResend).has_value());
}

TEST_CASE("a changed status waits for the shortest gap between statuses") {
    Controller c = tracking();
    c.browserStatus(kT0);
    c.received(selects(std::nullopt), kT0);
    CHECK_FALSE(c.browserStatus(kT0 + app::kBrowserStatusEvery - 1ms).has_value());
}

TEST_CASE("a changed status is sent after the shortest gap") {
    Controller c = tracking();
    c.browserStatus(kT0);
    c.received(selects(std::nullopt), kT0);
    CHECK(c.browserStatus(kT0 + app::kBrowserStatusEvery).value().reason == "no aircraft is selected");
}

TEST_CASE("the status says when the camera isn't held") {
    Controller c = connected();
    c.received(selects("BAW31A"), kT0);
    CHECK(reasonNow(c) == "Spyglass isn't holding the camera: acquire it first");
}

TEST_CASE("the status says when no sim is connected") {
    Controller c(session::Range::standard());
    c.received(selects("BAW31A"), kT0);
    CHECK(reasonNow(c) == "MSFS isn't connected");
}

TEST_CASE("the status says when the aircraft isn't in the sim") {
    Controller c = tracking(protocol::TargetState::NOT_FOUND);
    CHECK(reasonNow(c) == "BAW31A isn't in X-Plane");
}

TEST_CASE("the status says when another aircraft was chosen since") {
    Controller c = tracking();
    c.command(trackCmd("EZY41PR"), kT0);
    CHECK(reasonNow(c) == "Spyglass was told to follow EZY41PR instead");
}

TEST_CASE("the status says when following was stopped since") {
    Controller c = tracking();
    c.command(console::ClearTarget{}, kT0);
    CHECK(reasonNow(c) == "Spyglass was told to follow nothing: select BAW31A again");
}

TEST_CASE("the browser's aircraft chosen again in the console still counts as tracked") {
    Controller c = tracking();
    c.command(trackCmd("BAW31A"), kT0);
    CHECK(c.browserStatus(kT0).value().tracking == "BAW31A");
}

// --- Settings from the extension's menu

TEST_CASE("auto-zoom chosen in the browser is used") {
    Controller c = holding();
    c.received(asks(protocol::EsAutoZoom::SPOTTER, std::nullopt), kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kSpotterShare);
}

TEST_CASE("a label chosen in the browser is used") {
    Controller c = holding();
    c.received(asks(std::nullopt, protocol::BrowserLabel::ACTIVE), kT0);
    CHECK(c.neighboursWanted());
}

TEST_CASE("choosing a label in the browser leaves auto-zoom") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    c.received(asks(std::nullopt, protocol::BrowserLabel::ALL), kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kWideShare);
}

TEST_CASE("a setting chosen in the browser is shown in the console") {
    Controller c = connected();
    CHECK(c.received(asks(std::nullopt, protocol::BrowserLabel::ON), kT0) ==
          Lines{"Browser: labels on", "labels on: shown on the aircraft followed"});
}

TEST_CASE("the browser's on is auto-zoom wide, and wide is on to the browser") {
    Controller c = tracking();
    c.received(asks(protocol::EsAutoZoom::ON, std::nullopt), kT0);
    CHECK(c.command(console::Status{}, kT0).at(2) == "auto-zoom: wide");
    CHECK(c.browserStatus(kT0).value().autoZoom == protocol::EsAutoZoom::ON);
}

TEST_CASE("the status says which auto-zoom is in use") {
    Controller c = tracking();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    CHECK(c.browserStatus(kT0).value().autoZoom == protocol::EsAutoZoom::SPOTTER);
}

TEST_CASE("a label set in the console is sent to the browser") {
    Controller c = tracking();
    c.browserStatus(kT0);
    c.command(console::Label{console::LabelMode::All}, kT0);
    CHECK(c.browserStatus(kT0 + app::kBrowserStatusEvery).value().label == protocol::BrowserLabel::ALL);
}

// --- The camera and saved views from the extension's menu

TEST_CASE("acquire in the browser asks for the camera") {
    Controller c = connected();
    c.received(asksHold(true), kT0);
    CHECK(c.outgoing(kT0).value().hold);
}

TEST_CASE("release in the browser gives the camera back") {
    Controller c = holding();
    c.received(asksHold(false), kT0);
    CHECK_FALSE(c.outgoing(kT0).value().hold);
}

TEST_CASE("a view saved in the browser is saved") {
    Controller c = holding();
    c.received(asksSave("EGKK", "tower"), kT0);
    CHECK(c.viewsToSave()->airports.at(0).views.at(0).name == "tower");
}

TEST_CASE("a saved view picked in the browser moves the camera") {
    Controller c = holding();
    c.received(asksSave("EGKK", "tower"), kT0);
    c.command(console::Position{51.0, -0.1, 100}, kT0);
    c.received(asksLoad("EGKK", "tower"), kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(51.154355));
}

TEST_CASE("a view with a name that can't be saved is refused") {
    Controller c = holding();
    c.received(asksSave("EGKK", "the tower"), kT0);
    CHECK_FALSE(c.viewsToSave().has_value());
}

TEST_CASE("the status says the camera is held") {
    Controller c = tracking();
    CHECK(c.browserStatus(kT0).value().camera == protocol::BrowserCamera::HELD);
}

TEST_CASE("the status says the camera is being asked for") {
    Controller c = connected();
    c.received(selects(std::nullopt), kT0);
    c.received(asksHold(true), kT0);
    CHECK(c.browserStatus(kT0).value().camera == protocol::BrowserCamera::ASKING);
}

TEST_CASE("the status says the camera is free") {
    Controller c = connected();
    c.received(selects(std::nullopt), kT0);
    CHECK(c.browserStatus(kT0).value().camera == protocol::BrowserCamera::FREE);
}

TEST_CASE("the status lists the saved views, the last named airport's first") {
    Controller c = tracking();
    c.received(asksSave("EGCC", "tower"), kT0);
    c.received(asksSave("EGKK", "apron"), kT0);
    const auto views = c.browserStatus(kT0).value().views;
    CHECK((views.size() == 2 && views[0].icao == "EGKK" && views[1].icao == "EGCC"));
}

TEST_CASE("the status names the saved view the camera is at") {
    Controller c = tracking();
    c.received(asksSave("EGKK", "tower"), kT0);
    CHECK(c.browserStatus(kT0).value().at->name == "tower");
}

TEST_CASE("the status names no saved view once the camera moved away") {
    Controller c = tracking();
    c.received(asksSave("EGKK", "tower"), kT0);
    c.command(console::Position{51.0, -0.1, 100}, kT0);
    CHECK_FALSE(c.browserStatus(kT0).value().at.has_value());
}

TEST_CASE("the status offers the airport last named") {
    Controller c = tracking();
    c.received(asksSave("EGKK", "tower"), kT0);
    CHECK(c.browserStatus(kT0).value().airport == "EGKK");
}

TEST_CASE("the answer to the menu is sent to the browser") {
    Controller c = tracking();
    c.received(asks(std::nullopt, protocol::BrowserLabel::ON), kT0);
    CHECK(c.browserStatus(kT0).value().answer == "labels on: shown on the aircraft followed");
}

TEST_CASE("an answer to the menu isn't sent for long") {
    Controller c = tracking();
    c.received(asks(std::nullopt, protocol::BrowserLabel::ON), kT0);
    CHECK_FALSE(c.browserStatus(kT0 + app::kBrowserAnswerFor + 1ms).value().answer.has_value());
}

// --- Labels that only the followed aircraft can have, as the X-Plane plugin is too old for the others

namespace {

Controller labelsAll() {
    Controller c = tracking();
    c.received(asks(std::nullopt, protocol::BrowserLabel::ALL), kT0);
    return c;
}

// The plugin's report on the latest intent, with `others` if it knows of them.
void answered(Controller& c, std::optional<protocol::OthersReport> others = std::nullopt) {
    const auto intent = c.outgoing(kT0).value();
    auto state = report(protocol::CameraHold::HELD, intent.acquireId, intent.seq);
    state.others = std::move(others);
    c.received(state, kT0);
}

}  // namespace

TEST_CASE(
    "with an X-Plane plugin that doesn't list the others, the console says once that only the followed "
    "aircraft has a label") {
    Controller c = labelsAll();
    CHECK(c.labelsMissing() == Lines{});  // it hasn't answered yet
    answered(c);
    CHECK(c.labelsMissing().size() == 1);
    CHECK(c.labelsMissing() == Lines{});
}

TEST_CASE("the browser is told why only the followed aircraft has a label") {
    Controller c = labelsAll();
    answered(c);
    c.labelsMissing();
    CHECK(c.browserStatus(kT0).value().labelNote.has_value());
}

TEST_CASE("the note goes once the labels are for the followed aircraft alone") {
    Controller c = labelsAll();
    answered(c);
    c.labelsMissing();
    c.received(asks(std::nullopt, protocol::BrowserLabel::ON), kT0);
    c.labelsMissing();
    CHECK_FALSE(c.browserStatus(kT0).value().labelNote.has_value());
}

TEST_CASE("there is no note while the plugin lists the others, even if there are none") {
    Controller c = labelsAll();
    answered(c, protocol::OthersReport{.aircraft = {}, .zoom = 1});
    CHECK(c.labelsMissing() == Lines{});
    CHECK_FALSE(c.browserStatus(kT0).value().labelNote.has_value());
}

TEST_CASE("labels are wanted once they are on and the camera is held") {
    CHECK(labelsAll().labelsWanted());
    CHECK_FALSE(tracking().labelsWanted());
}

TEST_CASE("labels aren't wanted without the camera") {
    Controller c = connected();
    c.command(console::Label{console::LabelMode::On}, kT0);
    CHECK_FALSE(c.labelsWanted());
}

// --- The cameras on the website's map

TEST_CASE("the status says where the held camera is and whom it follows") {
    const auto at = tracking().browserStatus(kT0).value().cameraAt;
    REQUIRE(at);
    CHECK(at->latDeg == doctest::Approx(51.154355));
    CHECK(at->following == "BAW31A");
}

TEST_CASE("the status has no camera while it isn't held") {
    Controller c = connected();
    c.received(selects(std::nullopt), kT0);
    CHECK_FALSE(c.browserStatus(kT0).value().cameraAt.has_value());
}

TEST_CASE("the status says where the saved views are") {
    Controller c = tracking();
    c.received(asksSave("EGKK", "tower"), kT0);
    CHECK(c.browserStatus(kT0).value().views.at(0).latDeg == doctest::Approx(51.154355));
}
