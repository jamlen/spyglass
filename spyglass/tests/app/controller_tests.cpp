// The app's core for X-Plane: commands answer, changes are noticed (issue #19, ADR 0011).
#include <doctest/doctest.h>

#include "../support/app_fixtures.h"
#include "spyglass/app/controller.h"

using namespace spyglass;
using namespace std::chrono_literals;
using namespace spyglass::testing;
using app::Clock;
using app::Controller;

namespace {

// A report from the held camera with `count` presses of `key` counted since the plugin started.
void pressed(Controller& c, std::int64_t protocol::Keys::*key, std::int64_t count = 1) {
    protocol::Keys keys{};
    keys.*key = count;
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt, std::nullopt, keys), kT0);
}

protocol::View sentView(Controller& c) { return *c.outgoing(kT0)->view; }

Lines afterApplied(Controller& c, const console::Command& command, protocol::CameraHold camera,
                   std::optional<protocol::TargetReport> t = std::nullopt) {
    c.command(command, kT0);
    const auto seq = sentSeq(c, kT0);
    return c.received(report(camera, 1, seq, std::move(t)), kT0);
}

}  // namespace

// --- The plugin link

TEST_CASE("the first report from the plugin is noticed") {
    Controller c(session::Range::standard());
    CHECK(c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0) ==
          Lines{"X-Plane plugin connected"});
}

TEST_CASE("a plugin that goes quiet is noticed") {
    Controller c = connected();
    CHECK(c.tick(kT0 + app::kPluginSilence + 1ms) == Lines{"X-Plane plugin stopped answering"});
}

TEST_CASE("with no MSFS, an acquire before X-Plane connects is served when it does") {
    app::Controller c(session::Range::standard(), 0, sim::Sim::XPlane);
    CHECK(c.command(console::Acquire{}, kT0) ==
          Lines{"X-Plane plugin not connected yet: the camera will be taken when it answers"});
    const auto seq = sentSeq(c, kT0);
    CHECK(c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0) ==
          Lines{"X-Plane plugin connected"});
    CHECK(c.outgoing(kT0 + 1h)->hold);
    c.received(report(protocol::CameraHold::HELD, 1, seq), kT0);
    CHECK(c.command(console::Status{}, kT0).front() == "camera: held");
}

TEST_CASE("with no MSFS there is no label to turn on") {
    app::Controller c(session::Range::standard(), 0, sim::Sim::XPlane);
    CHECK(c.command(console::Label{console::LabelMode::On}, kT0) == Lines{"labels: only on Windows so far"});
    CHECK(c.command(console::Label{console::LabelMode::Off}, kT0) == Lines{"labels already off"});
    CHECK_FALSE(c.labelsWanted());
}

TEST_CASE("with no MSFS, X-Plane is still the sim after its plugin goes quiet") {
    app::Controller c(session::Range::standard(), 0, sim::Sim::XPlane);
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0);
    c.tick(kT0 + 1h);
    CHECK(c.activeSim() == sim::Sim::XPlane);
    CHECK(c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0 + 2h) ==
          Lines{"X-Plane plugin connected"});
}

TEST_CASE("a plugin quiet for less than the limit is still connected") {
    Controller c = connected();
    CHECK(c.tick(kT0 + app::kPluginSilence) == Lines{});
}

TEST_CASE("a plugin that goes quiet while holding loses the camera") {
    Controller c = holding();
    CHECK(c.tick(kT0 + app::kPluginSilence + 1ms) == Lines{"X-Plane plugin stopped answering: camera lost"});
}

TEST_CASE("an intent is sent as soon as it changes") {
    Controller c = connected();
    c.outgoing(kT0);
    c.command(console::Acquire{}, kT0);
    CHECK(c.outgoing(kT0 + 1ms).has_value());
}

TEST_CASE("an unchanged intent is not sent again within a second") {
    Controller c = connected();
    c.outgoing(kT0);
    CHECK_FALSE(c.outgoing(kT0 + app::kIntentResend - 1ms).has_value());
}

TEST_CASE("an unchanged intent is sent again after a second") {
    Controller c = connected();
    c.outgoing(kT0);
    CHECK(c.outgoing(kT0 + app::kIntentResend).has_value());
}

// --- Acquire and release

TEST_CASE("acquire is answered once the plugin holds the camera") {
    Controller c = connected();
    c.command(console::Acquire{}, kT0);
    const auto seq = sentSeq(c, kT0);
    CHECK(c.received(report(protocol::CameraHold::HELD, 1, seq), kT0) ==
          Lines{"camera held at 51.154355, -0.183988, 106.1 m, heading 269, pitch -5, zoom 2.0"});
}

TEST_CASE("acquire says nothing until the plugin answers") {
    Controller c = connected();
    CHECK(c.command(console::Acquire{}, kT0) == Lines{});
}

TEST_CASE("acquire before the plugin connects says it will wait") {
    Controller c(session::Range::standard());
    CHECK(c.command(console::Acquire{}, kT0) ==
          Lines{"MSFS not connected yet: the camera will be taken when it answers"});
}

TEST_CASE("acquire asks the plugin to hold the camera") {
    Controller c = connected();
    c.command(console::Acquire{}, kT0);
    CHECK(c.outgoing(kT0)->hold);
}

TEST_CASE("each acquire has a new id") {
    Controller c = holding();
    c.command(console::Release{}, kT0);
    c.command(console::Acquire{}, kT0);
    CHECK(c.outgoing(kT0)->acquireId == 2);
}

TEST_CASE("acquire ids are raised from the run's starting id") {
    Controller c(session::Range::standard(), 1765800000000);
    c.command(console::Acquire{}, kT0);
    CHECK(c.outgoing(kT0)->acquireId == 1765800000001);
}

TEST_CASE("a held report for an older acquire is not an answer") {
    Controller c = holding();
    c.command(console::Release{}, kT0);
    c.command(console::Acquire{}, kT0);
    const auto seq = sentSeq(c, kT0);
    CHECK(c.received(report(protocol::CameraHold::HELD, 1, seq), kT0) == Lines{});
}

TEST_CASE("the camera held without a position takes X-Plane's view") {
    Controller c = holding();
    CHECK(c.outgoing(kT0 + 1ms)->view->latDeg == doctest::Approx(51.154355));
}

TEST_CASE("a position given before the camera is held is kept") {
    Controller c = connected();
    c.command(console::Position{53.361379, -2.271891, 132.6}, kT0);
    c.command(console::Acquire{}, kT0);
    const auto seq = sentSeq(c, kT0);
    c.received(report(protocol::CameraHold::HELD, 1, seq), kT0);
    CHECK(c.outgoing(kT0 + app::kIntentResend)->view->latDeg == doctest::Approx(53.361379));
}

TEST_CASE("a camera no one confirms is reported after the wait") {
    Controller c = connected();
    c.command(console::Acquire{}, kT0);
    c.received(report(protocol::CameraHold::FREE, 1, std::nullopt), kT0 + app::kConfirmWait);
    CHECK(c.tick(kT0 + app::kConfirmWait + 1ms) ==
          Lines{"X-Plane didn't hand over the camera: still asking"});
}

TEST_CASE("acquire while holding says so") {
    Controller c = holding();
    CHECK(c.command(console::Acquire{}, kT0) == Lines{"camera already held"});
}

TEST_CASE("a view change in X-Plane loses the camera") {
    Controller c = holding();
    CHECK(c.received(report(protocol::CameraHold::LOST, 1, std::nullopt), kT0) ==
          Lines{"camera lost: you changed view in X-Plane. Type acquire to take it back"});
}

TEST_CASE("a lost camera is not held again until asked") {
    Controller c = holding();
    c.received(report(protocol::CameraHold::LOST, 1, std::nullopt), kT0);
    CHECK_FALSE(c.outgoing(kT0 + 1ms)->hold);
}

TEST_CASE("the plugin dropping the camera loses it") {
    Controller c = holding();
    CHECK(c.received(report(protocol::CameraHold::FREE, 1, std::nullopt), kT0) ==
          Lines{"camera lost: X-Plane released it. Type acquire to take it back"});
}

TEST_CASE("release is answered once the plugin lets go") {
    Controller c = holding();
    CHECK(afterApplied(c, console::Release{}, protocol::CameraHold::FREE) == Lines{"camera released"});
}

TEST_CASE("release stops holding the camera") {
    Controller c = holding();
    c.command(console::Release{}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->hold);
}

TEST_CASE("a report from before the release doesn't answer it") {
    Controller c = holding();
    c.command(console::Release{}, kT0);
    const auto seq = sentSeq(c, kT0);
    CHECK(c.received(report(protocol::CameraHold::HELD, 1, seq - 1), kT0) == Lines{});
}

TEST_CASE("a change waits the full time for its confirmation") {
    Controller c = holding();
    c.command(console::Release{}, kT0);
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), kT0 + app::kConfirmWait);
    CHECK(c.tick(kT0 + app::kConfirmWait) == Lines{});
}

TEST_CASE("release after a loss answers at once") {
    Controller c = holding();
    c.received(report(protocol::CameraHold::LOST, 1, std::nullopt), kT0);
    CHECK(c.command(console::Release{}, kT0) == Lines{"camera released"});
}

TEST_CASE("release without the camera says so") {
    Controller c = connected();
    CHECK(c.command(console::Release{}, kT0) == Lines{"camera not held"});
}

TEST_CASE("acquire after a release asks for X-Plane's view, not the last one") {
    Controller c = holding();
    afterApplied(c, console::Release{}, protocol::CameraHold::FREE);
    c.command(console::Acquire{}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->view.has_value());
}

TEST_CASE("acquire after a release is held where X-Plane's view moved to") {
    Controller c = holding();
    afterApplied(c, console::Release{}, protocol::CameraHold::FREE);
    c.command(console::Acquire{}, kT0);
    auto moved = report(protocol::CameraHold::HELD, 2, sentSeq(c, kT0));
    moved.view = {120, 90, 51.15, -0.19, 0, 1};
    CHECK(c.received(moved, kT0) ==
          Lines{"camera held at 51.150000, -0.190000, 120.0 m, heading 90, pitch 0, zoom 1.0"});
}

TEST_CASE("acquire after a loss asks for X-Plane's view, not the last one") {
    Controller c = holding();
    c.received(report(protocol::CameraHold::LOST, 1, std::nullopt), kT0);
    c.command(console::Acquire{}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->view.has_value());
}

TEST_CASE("a position given after a release is kept for the next acquire") {
    Controller c = holding();
    afterApplied(c, console::Release{}, protocol::CameraHold::FREE);
    c.command(console::Position{53.361379, -2.271891, 132.6}, kT0);
    c.command(console::Acquire{}, kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(53.361379));
}

TEST_CASE("status after a release shows the view is X-Plane's") {
    Controller c = holding();
    afterApplied(c, console::Release{}, protocol::CameraHold::FREE);
    CHECK(c.command(console::Status{}, kT0)[1] == "view: X-Plane's own");
}

TEST_CASE("quit while holding releases the camera") {
    Controller c = holding();
    c.command(console::Quit{}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->hold);
}

TEST_CASE("quit says what it does") {
    Controller c = holding();
    CHECK(c.command(console::Quit{}, kT0) == Lines{"releasing the camera and exiting"});
}

TEST_CASE("radar says it is EuroScope's") {
    Controller c = connected();
    CHECK(c.command(console::Radar{false}, kT0) ==
          Lines{"radar only works in EuroScope: type .spyglass radar on|off"});
    CHECK(c.command(console::SetClickKey{console::ClickKey::Alt}, kT0) ==
          Lines{"click only works in EuroScope: type .spyglass click ctrl|alt|shift"});
}

TEST_CASE("quit ends the app") {
    Controller c = connected();
    c.command(console::Quit{}, kT0);
    CHECK(c.quitting());
}

// --- Position

TEST_CASE("position while holding is answered once applied") {
    Controller c = holding();
    CHECK(afterApplied(c, console::Position{53.361379, -2.271891, 132.6}, protocol::CameraHold::HELD) ==
          Lines{"camera moved to 53.361379, -2.271891, 132.6 m, heading 269, pitch -5, zoom 2.0"});
}

TEST_CASE("position sends the new view") {
    Controller c = holding();
    c.command(console::Position{53.361379, -2.271891, 132.6}, kT0);
    CHECK(c.outgoing(kT0)->view->altM == doctest::Approx(132.6));
}

TEST_CASE("position without an altitude keeps the current one") {
    Controller c = holding();
    c.command(console::Position{53.361379, -2.271891, std::nullopt}, kT0);
    CHECK(c.outgoing(kT0)->view->altM == doctest::Approx(106.1));
}

TEST_CASE("position without the camera says where it will be") {
    Controller c = connected();
    CHECK(c.command(console::Position{53.361379, -2.271891, 132.6}, kT0) ==
          Lines{"the camera will be at 53.361379, -2.271891, 132.6 m, heading 269, pitch -5, zoom 2.0 when "
                "held"});
}

TEST_CASE("position without an altitude or a current one asks for it") {
    Controller c(session::Range::standard());
    CHECK(c.command(console::Position{53.36, -2.27, std::nullopt}, kT0) ==
          Lines{"give an altitude: there is no current one yet"});
}

TEST_CASE("position before X-Plane reports a view looks north and level") {
    Controller c(session::Range::standard());
    CHECK(
        c.command(console::Position{53.361379, -2.271891, 132.6}, kT0) ==
        Lines{"the camera will be at 53.361379, -2.271891, 132.6 m, heading 0, pitch 0, zoom 1.0 when held"});
}

// --- Targets

TEST_CASE("track is answered with the plugin's finding") {
    Controller c = holding();
    CHECK(afterApplied(c, trackCmd("EZY41PR"), protocol::CameraHold::HELD,
                       target("EZY41PR", protocol::TargetState::TRACKING, 2300)) ==
          Lines{"following EZY41PR, 2.3 km away, size unknown"});
}

TEST_CASE("track of an aircraft not in X-Plane says so") {
    Controller c = holding();
    CHECK(afterApplied(c, trackCmd("EZY41PY"), protocol::CameraHold::HELD,
                       target("EZY41PY", protocol::TargetState::NOT_FOUND)) ==
          Lines{"no aircraft EZY41PY in X-Plane: the camera keeps its aim"});
}

TEST_CASE("track of an aircraft with a bad position says so") {
    Controller c = holding();
    CHECK(afterApplied(c, trackCmd("EZY41PR"), protocol::CameraHold::HELD,
                       target("EZY41PR", protocol::TargetState::BAD_POSITION)) ==
          Lines{"EZY41PR has no usable position in X-Plane: the camera keeps its aim"});
}

TEST_CASE("a report from before the track command doesn't answer it") {
    Controller c = holding();
    c.command(trackCmd("EZY41PR"), kT0);
    const auto seq = sentSeq(c, kT0);
    CHECK(c.received(report(protocol::CameraHold::HELD, 1, seq - 1), kT0) == Lines{});
}

TEST_CASE("track without the camera says it will follow once held") {
    Controller c = connected();
    CHECK(c.command(trackCmd("EZY41PR"), kT0) == Lines{"will follow EZY41PR once the camera is held"});
}

TEST_CASE("track sends the target") {
    Controller c = holding();
    c.command(trackCmd("EZY41PR"), kT0);
    CHECK(c.outgoing(kT0)->target == "EZY41PR");
}

TEST_CASE("a track no one confirms is reported after the wait") {
    Controller c = holding();
    c.command(trackCmd("EZY41PR"), kT0);
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt), kT0 + app::kConfirmWait);
    CHECK(c.tick(kT0 + app::kConfirmWait + 1ms) == Lines{"X-Plane didn't confirm the change"});
}

namespace {

// following() saw EZY41PR at 2.3 km; a window later it is beyond the range and moving away.
const Clock::time_point kWindowLater = kT0 + session::kRangeTrendWindow;

protocol::XplaneState flownAway() {
    return report(protocol::CameraHold::HELD, 1, std::nullopt,
                  target("EZY41PR", protocol::TargetState::TRACKING, 10000));
}

}  // namespace

TEST_CASE("a target flying out of range is dropped") {
    Controller c = following();
    CHECK(c.received(flownAway(), kWindowLater) ==
          Lines{"EZY41PR is beyond 5 NM and moving away: back to the camera's view"});
}

TEST_CASE("a longer range keeps following a target beyond 5 NM") {
    Controller c = following();
    CHECK(c.command(console::SetRange{*session::Range::nauticalMiles(10)}, kT0) ==
          Lines{"range 10 NM: an aircraft beyond it is followed until it moves away"});
    CHECK(c.received(flownAway(), kWindowLater).empty());
    CHECK(c.outgoing(kWindowLater)->target == "EZY41PR");
}

TEST_CASE("a longer range follows a dropped target again") {
    Controller c = following();
    c.received(flownAway(), kWindowLater);
    CHECK(c.command(console::SetRange{*session::Range::nauticalMiles(10)}, kWindowLater) ==
          Lines{"range 10 NM: an aircraft beyond it is followed until it moves away",
                "following EZY41PR again"});
    CHECK(c.outgoing(kWindowLater)->target == "EZY41PR");
}

TEST_CASE("a range that is already set says so, and there is nothing to save") {
    Controller c = connected();
    CHECK(c.command(console::SetRange{session::Range::standard()}, kT0) == Lines{"range already 5 NM"});
    CHECK_FALSE(c.viewsToSave().has_value());
}

TEST_CASE("the range is kept for the next run") {
    Controller c = connected();
    c.command(console::SetRange{*session::Range::nauticalMiles(7.5)}, kT0);
    Controller next = connected();
    next.load(c.viewsToSave().value());
    CHECK(next.command(console::SetRange{*session::Range::nauticalMiles(7.5)}, kT0) ==
          Lines{"range already 7.5 NM"});
}

TEST_CASE("an arrival tracked beyond the range is followed while it closes in") {
    Controller c = holding();
    c.command(trackCmd("BAW31A"), kT0);
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt,
                      target("BAW31A", protocol::TargetState::TRACKING, 12000)),
               kT0);
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt,
                      target("BAW31A", protocol::TargetState::TRACKING, 11000)),
               kWindowLater);
    CHECK(c.outgoing(kWindowLater)->target == "BAW31A");
}

TEST_CASE("a target dropped for range is no longer sent") {
    Controller c = following();
    c.received(flownAway(), kWindowLater);
    CHECK_FALSE(c.outgoing(kWindowLater)->target.has_value());
}

TEST_CASE("a range report for an aircraft no longer followed is ignored") {
    Controller c = following();
    c.command(console::ClearTarget{}, kT0);
    CHECK(c.received(report(protocol::CameraHold::HELD, 1, std::nullopt,
                            target("EZY41PR", protocol::TargetState::TRACKING, 10000)),
                     kT0) == Lines{});
}

TEST_CASE("a report on the previous target doesn't answer a track") {
    Controller c = following();
    CHECK(afterApplied(c, trackCmd("BAW31A"), protocol::CameraHold::HELD,
                       target("EZY41PR", protocol::TargetState::TRACKING, 2300)) == Lines{});
}

TEST_CASE("a followed aircraft leaving X-Plane is noticed") {
    Controller c = following();
    CHECK(c.received(report(protocol::CameraHold::HELD, 1, std::nullopt,
                            target("EZY41PR", protocol::TargetState::NOT_FOUND, 2300)),
                     kT0) == Lines{"EZY41PR is no longer in X-Plane: the camera keeps its aim"});
}

TEST_CASE("a followed aircraft coming back is noticed") {
    Controller c = following();
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt,
                      target("EZY41PR", protocol::TargetState::NOT_FOUND)),
               kT0);
    CHECK(c.received(report(protocol::CameraHold::HELD, 1, std::nullopt,
                            target("EZY41PR", protocol::TargetState::TRACKING, 2400)),
                     kT0) == Lines{"following EZY41PR, 2.4 km away, size unknown"});
}

TEST_CASE("none while holding is answered once applied") {
    Controller c = following();
    CHECK(afterApplied(c, console::ClearTarget{}, protocol::CameraHold::HELD) ==
          Lines{"no target: the camera rests at its view"});
}

TEST_CASE("none clears the target") {
    Controller c = following();
    c.command(console::ClearTarget{}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->target.has_value());
}

TEST_CASE("none without the camera answers at once") {
    Controller c = connected();
    CHECK(c.command(console::ClearTarget{}, kT0) == Lines{"no target: the camera rests at its view"});
}

TEST_CASE("a followed aircraft's wingspan is shown when the sim gives it") {
    Controller c = holding();
    CHECK(afterApplied(c, trackCmd("UAE1CL"), protocol::CameraHold::HELD,
                       target("UAE1CL", protocol::TargetState::TRACKING, 1100, 79.8)) ==
          Lines{"following UAE1CL, 1.1 km away, 80 m wingspan"});
}

TEST_CASE("a followed aircraft's type is shown when the sim gives it") {
    Controller c = holding();
    CHECK(afterApplied(c, trackCmd("UAE1CL"), protocol::CameraHold::HELD,
                       target("UAE1CL", protocol::TargetState::TRACKING, 1100, 79.8, "A388")) ==
          Lines{"following UAE1CL, 1.1 km away, A388, 80 m wingspan"});
}

TEST_CASE("a followed aircraft of unknown size says so") {
    Controller c = holding();
    CHECK(afterApplied(c, trackCmd("UAE1CL"), protocol::CameraHold::HELD,
                       target("UAE1CL", protocol::TargetState::TRACKING, 1100, std::nullopt, "ZZZZ")) ==
          Lines{"following UAE1CL, 1.1 km away, ZZZZ, size unknown"});
}

TEST_CASE("track of the target already followed says so") {
    Controller c = following();
    CHECK(c.command(trackCmd("EZY41PR"), kT0) == Lines{"already following EZY41PR"});
}

TEST_CASE("track of a target dropped for range follows it again") {
    Controller c = following();
    c.received(flownAway(), kWindowLater);
    c.command(trackCmd("EZY41PR"), kWindowLater);
    CHECK(c.outgoing(kWindowLater)->target == "EZY41PR");
}

// --- Status and help

TEST_CASE("status shows the camera, view, target and link") {
    Controller c = following();
    CHECK(c.command(console::Status{}, kT0) ==
          Lines{"camera: held", "view: 51.154355, -0.183988, 106.1 m, heading 269, pitch -5, zoom 2.0",
                "auto-zoom: off", "cinematic: on, at up to 30 degrees a second", "framing: centred",
                "labels: off", "target: following EZY41PR, 2.3 km away, size unknown", "range: 5 NM",
                "sim: X-Plane, connected", "airport: none: name one, as position list EGCC", "voice: off"});
}

TEST_CASE("status before anything is known says so") {
    Controller c(session::Range::standard());
    CHECK(c.command(console::Status{}, kT0) ==
          Lines{"camera: not held", "view: MSFS's own", "auto-zoom: off",
                "cinematic: on, at up to 30 degrees a second", "framing: centred", "labels: off",
                "target: none", "range: 5 NM", "sim: MSFS, not connected",
                "airport: none: name one, as position list EGCC", "voice: off"});
}

TEST_CASE("help lists the commands") {
    Controller c = connected();
    CHECK(c.command(console::Help{}, kT0) == Lines{console::helpText()});
}

// --- Named views per airport (issue #44)

namespace {

// The tower view X-Plane reports is at EGKK; EGCC's is far from it.
const protocol::View kEgccTower{124.9, 240, 53.361379, -2.271891, -3, 4};
const protocol::View kEgkkPark{80, 90, 51.16, -0.17, 0, 1.5};

console::ViewRef ref(const char* icao, const char* name) {
    return {icao ? session::Icao::parse(icao) : std::nullopt, *session::ViewName::parse(name)};
}

protocol::SavedViews saved(std::vector<protocol::AirportViews> airports) {
    return protocol::SavedViews{std::move(airports), std::nullopt, std::nullopt, std::nullopt, std::nullopt};
}

protocol::AirportViews at(const char* icao, std::vector<protocol::NamedView> views,
                          std::optional<std::string> marked = std::nullopt) {
    return {std::move(marked), icao, std::move(views)};
}

// A controller holding the camera, with EGCC's tower and EGKK's park view loaded.
Controller withViews() {
    Controller c = holding();
    c.load(saved({at("EGCC", {{"tower", kEgccTower}}), at("EGKK", {{"park", kEgkkPark}})}));
    return c;
}

}  // namespace

TEST_CASE("loading says how many views are saved, at how many airports") {
    Controller c = connected();
    CHECK(c.load(saved({at("EGCC", {{"tower", kEgccTower}, {"park", kEgkkPark}}),
                        at("EGKK", {{"park", kEgkkPark}})})) ==
          Lines{"3 saved views at 2 airports: position list shows them"});
}

TEST_CASE("loading nothing says nothing") {
    Controller c = connected();
    CHECK(c.load(saved({})) == Lines{});
}

TEST_CASE("a saved view that can't be a camera view is reported") {
    Controller c = connected();
    protocol::View bad = kEgccTower;
    bad.latDeg = 91;
    CHECK(c.load(saved({at("EGCC", {{"tower", bad}})}))[0] ==
          "[APP-VIEWS-LOAD] 1 saved view can't be used: it is dropped");
}

TEST_CASE("a saved view that can't be a camera view isn't kept") {
    Controller c = connected();
    protocol::View bad = kEgccTower;
    bad.latDeg = 91;
    c.load(saved({at("EGCC", {{"tower", bad}, {"park", kEgkkPark}})}));
    CHECK(c.command(console::ListViews{session::Icao::parse("EGCC")}, kT0) == Lines{"EGCC: park (default)"});
}

TEST_CASE("acquire takes the camera where it is, even with views saved nearby") {
    Controller c = connected();
    c.load(saved({at("EGKK", {{"park", kEgkkPark}})}));
    c.command(console::Acquire{}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->view.has_value());
}

TEST_CASE("position save keeps the sim's camera view") {
    Controller c = holding();
    c.command(console::SaveView{ref("EGKK", "tower")}, kT0);
    CHECK(c.viewsToSave()->airports.at(0).views.at(0).view.zoom == doctest::Approx(2));
}

TEST_CASE("position save says what it saved") {
    Controller c = holding();
    CHECK(c.command(console::SaveView{ref("egkk", "tower")}, kT0) ==
          Lines{"saved EGKK tower: 51.154355, -0.183988, 106.1 m, heading 269, pitch -5, zoom 2.0"});
}

TEST_CASE("position save under a name used before says it saved over it") {
    Controller c = withViews();
    CHECK(c.command(console::SaveView{ref("EGCC", "tower")}, kT0)[0].starts_with("saved over EGCC tower: "));
}

TEST_CASE("position save works before the camera is held") {
    Controller c = connected();
    c.command(console::SaveView{ref("EGKK", "apron")}, kT0);
    CHECK(c.viewsToSave()->airports.at(0).views.at(0).name == "apron");
}

TEST_CASE("position save with no airport in context says so") {
    Controller c = holding();
    CHECK(c.command(console::SaveView{ref(nullptr, "tower")}, kT0) ==
          Lines{"no airport in context: type position save <ICAO> tower"});
}

TEST_CASE("position save before the sim has said where its camera is says so") {
    Controller c(session::Range::standard());
    CHECK(c.command(console::SaveView{ref("EGKK", "tower")}, kT0) ==
          Lines{"no camera view to save yet: MSFS hasn't said where its camera is"});
}

TEST_CASE("the airport last named is the one in context") {
    Controller c = holding();
    c.command(console::SaveView{ref("EGLL", "tower")}, kT0);
    CHECK(c.command(console::ListViews{}, kT0) == Lines{"EGLL: tower (default)"});
}

TEST_CASE("the only airport with views near the camera is the one in context") {
    Controller c = withViews();
    CHECK(c.command(console::ListViews{}, kT0) == Lines{"EGKK: park (default)"});
}

TEST_CASE("an ICAO typed wins over the airport in context") {
    Controller c = withViews();
    CHECK(c.command(console::ListViews{session::Icao::parse("EGCC")}, kT0) == Lines{"EGCC: tower (default)"});
}

TEST_CASE("status says which airport is in context, and why") {
    Controller c = withViews();
    CHECK(c.command(console::Status{}, kT0).at(9) == "airport: EGKK, whose views are nearby");
}

TEST_CASE("position load moves the camera to the saved view") {
    Controller c = withViews();
    c.command(console::LoadView{ref("EGCC", "tower")}, kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(53.361379));
}

TEST_CASE("position load restores the saved zoom") {
    Controller c = withViews();
    c.command(console::LoadView{ref("EGCC", "tower")}, kT0);
    CHECK(c.outgoing(kT0)->view->zoom == doctest::Approx(4));
}

TEST_CASE("position load restores the saved heading") {
    Controller c = withViews();
    c.command(console::LoadView{ref("EGCC", "tower")}, kT0);
    CHECK(c.outgoing(kT0)->view->headingDeg == doctest::Approx(240));
}

TEST_CASE("position load is confirmed once the sim applies it") {
    Controller c = withViews();
    CHECK(afterApplied(c, console::LoadView{ref("EGCC", "tower")}, protocol::CameraHold::HELD) ==
          Lines{"camera moved to 53.361379, -2.271891, 124.9 m, heading 240, pitch -3, zoom 4.0"});
}

TEST_CASE("position load makes its airport the one in context") {
    Controller c = holding();
    // EGCB's view near EGCC's tower leaves no single airport nearby.
    c.load(saved({at("EGCC", {{"tower", kEgccTower}}), at("EGCB", {{"field", kEgccTower}})}));
    c.command(console::LoadView{ref("EGCC", "tower")}, kT0);
    CHECK(c.command(console::ListViews{}, kT0) == Lines{"EGCC: tower (default)"});
}

TEST_CASE("position load with a name not saved says how to list them") {
    Controller c = withViews();
    CHECK(c.command(console::LoadView{ref("EGCC", "roof")}, kT0) ==
          Lines{"no view roof at EGCC: position list EGCC shows them"});
}

TEST_CASE("position load while not held says where the camera will be") {
    Controller c = connected();
    c.load(saved({at("EGCC", {{"tower", kEgccTower}})}));
    CHECK(c.command(console::LoadView{ref("EGCC", "tower")}, kT0) ==
          Lines{"the camera will be at 53.361379, -2.271891, 124.9 m, heading 240, pitch -3, zoom 4.0 when "
                "held"});
}

TEST_CASE("acquire with a view takes the camera") {
    Controller c = connected();
    c.load(saved({at("EGCC", {{"tower", kEgccTower}})}));
    c.command(console::Acquire{ref("EGCC", "tower")}, kT0);
    CHECK(c.outgoing(kT0)->hold);
}

TEST_CASE("acquire with a view starts there") {
    Controller c = connected();
    c.load(saved({at("EGCC", {{"tower", kEgccTower}})}));
    c.command(console::Acquire{ref("EGCC", "tower")}, kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(53.361379));
}

TEST_CASE("acquire with a view not saved doesn't take the camera") {
    Controller c = connected();
    c.command(console::Acquire{ref("EGCC", "tower")}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->hold);
}

TEST_CASE("acquire with a view while held moves the camera there") {
    Controller c = withViews();
    c.command(console::Acquire{ref("EGCC", "tower")}, kT0);
    CHECK(c.outgoing(kT0)->view->latDeg == doctest::Approx(53.361379));
}

TEST_CASE("position list marks the view marked as default") {
    Controller c = connected();
    c.load(saved({at("EGCC", {{"tower", kEgccTower}, {"park", kEgkkPark}}, "park")}));
    CHECK(c.command(console::ListViews{session::Icao::parse("EGCC")}, kT0) ==
          Lines{"EGCC: tower, park (default)"});
}

TEST_CASE("position list at an airport with no views says so") {
    Controller c = withViews();
    CHECK(c.command(console::ListViews{session::Icao::parse("EDDF")}, kT0) ==
          Lines{"no views saved at EDDF"});
}

TEST_CASE("position list with no airport in context says so") {
    Controller c = holding();
    CHECK(c.command(console::ListViews{}, kT0) == Lines{"no airport in context: type position list <ICAO>"});
}

TEST_CASE("position default marks the view") {
    Controller c = withViews();
    c.command(console::SaveView{ref("EGKK", "tower")}, kT0);
    c.command(console::DefaultView{ref("EGKK", "tower")}, kT0);
    CHECK(c.viewsToSave()->airports.at(1).defaultView == "tower");
}

TEST_CASE("position default says so") {
    Controller c = withViews();
    CHECK(c.command(console::DefaultView{ref("EGKK", "park")}, kT0) ==
          Lines{"EGKK park is the default view"});
}

TEST_CASE("position default with a name not saved says so") {
    Controller c = withViews();
    CHECK(c.command(console::DefaultView{ref("EGKK", "roof")}, kT0) ==
          Lines{"no view roof at EGKK: position list EGKK shows them"});
}

TEST_CASE("position rename renames the view, and saves it") {
    Controller c = withViews();
    CHECK(c.command(console::RenameView{ref("EGCC", "tower"), *session::ViewName::parse("cab")}, kT0) ==
          Lines{"renamed EGCC tower to cab"});
    CHECK(c.viewsToSave()->airports.at(0).views.at(0).name == "cab");
}

TEST_CASE("position rename without an ICAO uses the airport in context") {
    Controller c = withViews();
    const console::ViewRef park{std::nullopt, *session::ViewName::parse("park")};
    CHECK(c.command(console::RenameView{park, *session::ViewName::parse("fence")}, kT0) ==
          Lines{"renamed EGKK park to fence"});
}

TEST_CASE("position rename to a name already used changes nothing") {
    Controller c = connected();
    c.load(saved({at("EGCC", {{"tower", kEgccTower}, {"park", kEgkkPark}})}));
    CHECK(c.command(console::RenameView{ref("EGCC", "tower"), *session::ViewName::parse("park")}, kT0) ==
          Lines{"there is already a view park at EGCC"});
    CHECK_FALSE(c.viewsToSave().has_value());
}

TEST_CASE("position rename with a name not saved says how to list them") {
    Controller c = withViews();
    CHECK(c.command(console::RenameView{ref("EGCC", "roof"), *session::ViewName::parse("cab")}, kT0) ==
          Lines{"no view roof at EGCC: position list EGCC shows them"});
}

TEST_CASE("position rename with no airport in context says what to type") {
    Controller c = holding();
    const console::ViewRef tower{std::nullopt, *session::ViewName::parse("tower")};
    CHECK(c.command(console::RenameView{tower, *session::ViewName::parse("cab")}, kT0) ==
          Lines{"no airport in context: type position rename <ICAO> tower cab"});
}

TEST_CASE("position delete removes the view") {
    Controller c = withViews();
    c.command(console::DeleteView{ref("EGCC", "tower")}, kT0);
    CHECK(c.viewsToSave()->airports.size() == 1);
}

TEST_CASE("position delete says so") {
    Controller c = withViews();
    CHECK(c.command(console::DeleteView{ref("EGCC", "tower")}, kT0) == Lines{"removed EGCC tower"});
}

TEST_CASE("a view brought back has its place again, and so is the default if it was the first") {
    Controller c = holding();
    c.windowShown(true);
    for (const char* name : {"tower", "pier", "roof"}) c.command(console::SaveView{ref("EGCC", name)}, kT0);
    c.command(console::DeleteView{ref("EGCC", "tower")}, kT0);
    CHECK_FALSE(c.uiState(kT0 + 1s)->views.empty());
    c.command(console::UndeleteView{}, kT0);
    const auto views = c.uiState(kT0 + 2s)->views;
    REQUIRE(views.size() == 3);
    CHECK(views[0].name == "tower");
    CHECK(views[0].isDefault);
    CHECK(views[2].name == "roof");
}

TEST_CASE("the view removed last can be brought back, once, as the default if it was") {
    Controller c = holding();
    CHECK(c.command(console::UndeleteView{}, kT0) ==
          Lines{"no view has been removed since Spyglass started"});
    c.command(console::SaveView{ref("EGCC", "tower")}, kT0);
    c.command(console::SaveView{ref("EGCC", "pier")}, kT0);
    c.command(console::DefaultView{ref("EGCC", "pier")}, kT0);
    c.command(console::DeleteView{ref("EGCC", "pier")}, kT0);
    CHECK(c.command(console::UndeleteView{}, kT0) == Lines{"brought back EGCC pier"});
    CHECK(c.command(console::DefaultView{ref("EGCC", "pier")}, kT0).size() == 1);
    c.command(console::DeleteView{ref("EGCC", "tower")}, kT0);
    c.command(console::SaveView{ref("EGCC", "tower")}, kT0);
    CHECK(c.command(console::UndeleteView{}, kT0) ==
          Lines{"there is another EGCC tower now: rename or delete that first"});
}

TEST_CASE("loaded views aren't to be saved again") {
    Controller c = withViews();
    CHECK_FALSE(c.viewsToSave().has_value());
}

TEST_CASE("views written aren't offered again") {
    Controller c = holding();
    c.command(console::SaveView{ref("EGKK", "tower")}, kT0);
    c.viewsSaved();
    CHECK_FALSE(c.viewsToSave().has_value());
}

TEST_CASE("views not yet written are offered again") {
    Controller c = holding();
    c.command(console::SaveView{ref("EGKK", "tower")}, kT0);
    c.viewsToSave();
    CHECK(c.viewsToSave().has_value());
}

// --- MSFS, and switching between the sims

namespace {

sim::Report msfsReport(sim::Camera camera, std::int64_t acquireId, std::optional<std::int64_t> applied) {
    sim::Report r;
    r.acquireId = acquireId;
    r.appliedSeq = applied;
    r.camera = camera;
    r.view = kTowerView;
    return r;
}

// A controller connected to MSFS, without the camera.
Controller msfsConnected() {
    Controller c(session::Range::standard());
    c.received(sim::Sim::Msfs, msfsReport(sim::Camera::NotAcquired, 0, std::nullopt), kT0);
    return c;
}

// A controller holding MSFS's camera at the tower view.
Controller msfsHolding() {
    Controller c = msfsConnected();
    c.command(console::Acquire{}, kT0);
    c.received(sim::Sim::Msfs, msfsReport(sim::Camera::Acquired, 1, sentSeq(c, kT0)), kT0);
    return c;
}

}  // namespace

TEST_CASE("MSFS is the sim until X-Plane answers") {
    CHECK(Controller(session::Range::standard()).activeSim() == sim::Sim::Msfs);
}

TEST_CASE("the first report from MSFS is noticed") {
    Controller c(session::Range::standard());
    CHECK(c.received(sim::Sim::Msfs, msfsReport(sim::Camera::NotAcquired, 0, std::nullopt), kT0) ==
          Lines{"MSFS connected"});
}

TEST_CASE("MSFS holding the camera is held") {
    Controller c = msfsConnected();
    c.command(console::Acquire{}, kT0);
    CHECK(c.received(sim::Sim::Msfs, msfsReport(sim::Camera::Acquired, 1, sentSeq(c, kT0)), kT0) ==
          Lines{"camera held at 51.154355, -0.183988, 106.1 m, heading 269, pitch -5, zoom 2.0"});
}

TEST_CASE("another add-on taking MSFS's camera loses it") {
    Controller c = msfsHolding();
    CHECK(c.received(sim::Sim::Msfs, msfsReport(sim::Camera::AcquiredByOther, 1, std::nullopt), kT0) ==
          Lines{"camera lost: another add-on took it. Type acquire to take it back"});
}

TEST_CASE("add-on cameras switched off in MSFS lose the camera") {
    Controller c = msfsHolding();
    CHECK(c.received(sim::Sim::Msfs, msfsReport(sim::Camera::UserDisabled, 1, std::nullopt), kT0) ==
          Lines{"camera lost: add-on cameras are disabled in the sim. Type acquire to take it back"});
}

TEST_CASE("MSFS refusing an update interrupts the camera") {
    Controller c = msfsHolding();
    auto r = msfsReport(sim::Camera::Acquired, 1, std::nullopt);
    r.lastRejection = kT0;
    c.received(sim::Sim::Msfs, r, kT0);
    CHECK(c.command(console::Status{}, kT0)[0] == "camera: held, interrupted");
}

TEST_CASE("a rejection already seen doesn't keep the camera interrupted") {
    Controller c = msfsHolding();
    auto r = msfsReport(sim::Camera::Acquired, 1, std::nullopt);
    r.lastRejection = kT0;
    c.received(sim::Sim::Msfs, r, kT0);
    const auto later = kT0 + session::ownership::kQuietSpell + 1ms;
    c.tick(later);
    c.received(sim::Sim::Msfs, r, later);
    CHECK(c.command(console::Status{}, later)[0] == "camera: held");
}

TEST_CASE("MSFS lines name MSFS") {
    Controller c = msfsHolding();
    c.command(trackCmd("EZY41PR"), kT0);
    auto r = msfsReport(sim::Camera::Acquired, 1, sentSeq(c, kT0));
    r.target = target("EZY41PR", protocol::TargetState::NOT_FOUND);
    CHECK(c.received(sim::Sim::Msfs, r, kT0) ==
          Lines{"no aircraft EZY41PR in MSFS: the camera keeps its aim"});
}

TEST_CASE("MSFS going quiet while holding loses the camera") {
    Controller c = msfsHolding();
    CHECK(c.tick(kT0 + app::kPluginSilence + 1ms) == Lines{"MSFS stopped answering: camera lost"});
}

TEST_CASE("the X-Plane plugin answering switches to X-Plane") {
    Controller c = msfsConnected();
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0);
    CHECK(c.activeSim() == sim::Sim::XPlane);
}

TEST_CASE("switching from a connected MSFS says so") {
    Controller c = msfsConnected();
    CHECK(c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0) ==
          Lines{"X-Plane plugin connected: using X-Plane instead of MSFS"});
}

TEST_CASE("switching while holding MSFS's camera says it is released") {
    Controller c = msfsHolding();
    CHECK(
        c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0) ==
        Lines{"X-Plane plugin connected: using X-Plane, and MSFS's camera is released. Type acquire to take "
              "X-Plane's"});
}

TEST_CASE("switching while holding MSFS's camera stops holding it") {
    Controller c = msfsHolding();
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0);
    CHECK_FALSE(c.outgoing(kT0 + 1ms)->hold);
}

TEST_CASE("switching forgets MSFS's view") {
    Controller c = msfsHolding();
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0);
    CHECK_FALSE(c.outgoing(kT0 + 1ms)->view.has_value());
}

TEST_CASE("MSFS reports while X-Plane is used change nothing") {
    Controller c = msfsConnected();
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0);
    c.command(console::Acquire{}, kT0);
    CHECK(c.received(sim::Sim::Msfs, msfsReport(sim::Camera::Acquired, 1, sentSeq(c, kT0)), kT0) == Lines{});
}

TEST_CASE("X-Plane going quiet goes back to MSFS") {
    Controller c = connected();
    c.tick(kT0 + app::kPluginSilence + 1ms);
    CHECK(c.activeSim() == sim::Sim::Msfs);
}

TEST_CASE("X-Plane going quiet with MSFS connected says MSFS is used") {
    Controller c = msfsConnected();
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0);
    c.received(sim::Sim::Msfs, msfsReport(sim::Camera::NotAcquired, 0, std::nullopt), kT0 + 2s);
    CHECK(c.tick(kT0 + app::kPluginSilence + 1ms) == Lines{"X-Plane plugin stopped answering", "using MSFS"});
}

TEST_CASE("MSFS going quiet while X-Plane is used says nothing") {
    Controller c = msfsConnected();
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt), kT0 + 2s);
    CHECK(c.tick(kT0 + app::kPluginSilence + 1ms) == Lines{});
}

TEST_CASE("MSFS connecting while X-Plane is used says nothing") {
    Controller c = connected();
    CHECK(c.received(sim::Sim::Msfs, msfsReport(sim::Camera::NotAcquired, 0, std::nullopt), kT0) == Lines{});
}

TEST_CASE("going back to MSFS forgets X-Plane's view") {
    Controller c = connected();
    c.tick(kT0 + app::kPluginSilence + 1ms);
    CHECK(c.command(console::Position{51.15, -0.19, std::nullopt}, kT0 + app::kPluginSilence + 1ms) ==
          Lines{"give an altitude: there is no current one yet"});
}

TEST_CASE("the sim in use is sent the intent as it is") {
    Controller c = msfsHolding();
    CHECK(c.intentFor(sim::Sim::Msfs, *c.outgoing(kT0 + 1s)).hold);
}

TEST_CASE("the sim not in use is sent no hold") {
    Controller c = msfsHolding();
    CHECK_FALSE(c.intentFor(sim::Sim::XPlane, *c.outgoing(kT0 + 1s)).hold);
}

TEST_CASE("the sim not in use is sent no target") {
    Controller c = msfsHolding();
    c.command(trackCmd("EZY41PR"), kT0);
    CHECK_FALSE(c.intentFor(sim::Sim::XPlane, *c.outgoing(kT0)).target.has_value());
}

TEST_CASE("the sim in use is sent the target") {
    Controller c = msfsHolding();
    c.command(trackCmd("EZY41PR"), kT0);
    CHECK(c.intentFor(sim::Sim::Msfs, *c.outgoing(kT0)).target == "EZY41PR");
}

TEST_CASE("a report without a view keeps the sim's last view") {
    Controller c = msfsConnected();
    auto r = msfsReport(sim::Camera::NotAcquired, 0, std::nullopt);
    r.view.reset();
    c.received(sim::Sim::Msfs, r, kT0);
    c.command(console::Acquire{}, kT0);
    auto held = msfsReport(sim::Camera::Acquired, 1, sentSeq(c, kT0));
    held.view.reset();
    CHECK(c.received(sim::Sim::Msfs, held, kT0) ==
          Lines{"camera held at 51.154355, -0.183988, 106.1 m, heading 269, pitch -5, zoom 2.0"});
}

// --- Cinematic: how the camera goes to a new target

TEST_CASE("the camera swings to a new target to start with") {
    Controller c = connected();
    CHECK(c.outgoing(kT0)->cutToTarget == false);
}

TEST_CASE("cinematic off asks the sim to cut to a new target, and on to swing again") {
    Controller c = holding();
    CHECK(afterApplied(c, console::Cinematic{false}, protocol::CameraHold::HELD) ==
          Lines{"cinematic off: the camera jumps straight to a new aircraft"});
    c.command(console::Track{*rig::Callsign::parse("BAW31A")}, kT0);
    CHECK(c.outgoing(kT0)->cutToTarget == true);
    c.command(console::Cinematic{true}, kT0);
    CHECK(c.outgoing(kT0)->cutToTarget == false);
}

TEST_CASE("cinematic that is already set says so") {
    Controller c = connected();
    CHECK(c.command(console::Cinematic{true}, kT0) ==
          Lines{"cinematic already on, at up to 30 degrees a second"});
    CHECK(c.command(console::Cinematic{false}, kT0) ==
          Lines{"cinematic off: the camera jumps straight to a new aircraft"});
    CHECK(c.command(console::Cinematic{false}, kT0) == Lines{"cinematic already off"});
}

TEST_CASE("cinematic is kept for the next run") {
    Controller c = connected();
    c.command(console::Cinematic{false}, kT0);
    const auto kept = c.viewsToSave().value();
    CHECK(kept.cinematic == false);
    Controller next = connected();
    CHECK(next.load(kept).empty());
    CHECK_FALSE(next.viewsToSave().has_value());
    CHECK(next.outgoing(kT0)->cutToTarget == true);
}

TEST_CASE("cinematic with a speed asks the sim to swing at it") {
    Controller c = holding();
    CHECK(c.outgoing(kT0)->panDegPerSecond == rig::kPanDegPerSecond);
    CHECK(afterApplied(c, console::Cinematic{true, 60}, protocol::CameraHold::HELD) ==
          Lines{"cinematic on: the camera swings to a new aircraft, at up to 60 degrees a second"});
    CHECK(c.outgoing(kT0 + 2s)->panDegPerSecond == 60);
    CHECK(c.command(console::Cinematic{true, 60}, kT0) ==
          Lines{"cinematic already on, at up to 60 degrees a second"});
}

TEST_CASE("cinematic's speed is kept while it is off, and for the next run") {
    Controller c = connected();
    c.command(console::Cinematic{true, 60}, kT0);
    c.command(console::Cinematic{false}, kT0);
    Controller next = connected();
    next.load(c.viewsToSave().value());
    CHECK(next.command(console::Cinematic{true}, kT0) ==
          Lines{"cinematic on: the camera swings to a new aircraft, at up to 60 degrees a second"});
    CHECK(next.outgoing(kT0)->panDegPerSecond == 60);
}

TEST_CASE("views saved before cinematic existed leave it on, at the usual speed") {
    Controller c = connected();
    c.load(saved({}));
    CHECK(c.outgoing(kT0)->cutToTarget == false);
    CHECK(c.outgoing(kT0 + 2s)->panDegPerSecond == rig::kPanDegPerSecond);
}

TEST_CASE("views saved before the range could be set leave it at 5 NM") {
    Controller c = connected();
    c.load(saved({}));
    CHECK(c.command(console::SetRange{session::Range::standard()}, kT0) == Lines{"range already 5 NM"});
}

// --- Auto-zoom

TEST_CASE("auto-zoom is off to start with") {
    Controller c = connected();
    CHECK_FALSE(c.outgoing(kT0)->autoZoom);
}

TEST_CASE("autozoom wide asks the sim to zoom with the target's distance") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kWideShare);
}

TEST_CASE("autozoom spotter asks the sim to frame the target close up") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kSpotterShare);
}

TEST_CASE("autozoom spotter while holding is answered once applied") {
    Controller c = holding();
    CHECK(afterApplied(c, console::AutoZoom{console::AutoZoomMode::Spotter}, protocol::CameraHold::HELD) ==
          Lines{"auto-zoom spotter: the zoom follows the target's distance, close up"});
}

TEST_CASE("autozoom spotter after wide is sent") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    c.outgoing(kT0);
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kSpotterShare);
}

TEST_CASE("autozoom spotter that is already set says so") {
    Controller c = connected();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    CHECK(c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0) ==
          Lines{"auto-zoom already spotter"});
}

TEST_CASE("status shows auto-zoom spotter") {
    Controller c = connected();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    CHECK(c.command(console::Status{}, kT0).at(2) == "auto-zoom: spotter");
}

TEST_CASE("autozoom off stops it") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    c.command(console::AutoZoom{console::AutoZoomMode::Off}, kT0);
    CHECK_FALSE(c.outgoing(kT0)->autoZoom);
}

TEST_CASE("autozoom wide while holding is answered once applied") {
    Controller c = holding();
    CHECK(afterApplied(c, console::AutoZoom{console::AutoZoomMode::Wide}, protocol::CameraHold::HELD) ==
          Lines{"auto-zoom wide: the zoom follows the target's distance, with room around it"});
}

TEST_CASE("autozoom off while holding is answered once applied") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    CHECK(afterApplied(c, console::AutoZoom{console::AutoZoomMode::Off}, protocol::CameraHold::HELD) ==
          Lines{"auto-zoom off: the zoom is the view's"});
}

TEST_CASE("autozoom without the camera answers at once") {
    Controller c = connected();
    CHECK(c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0) ==
          Lines{"auto-zoom wide: the zoom follows the target's distance, with room around it"});
}

TEST_CASE("autozoom that is already set says so") {
    Controller c = holding();
    CHECK(c.command(console::AutoZoom{console::AutoZoomMode::Off}, kT0) == Lines{"auto-zoom already off"});
}

TEST_CASE("autozoom wide is kept through a release and the next acquire") {
    Controller c = holding();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    c.command(console::Release{}, kT0);
    c.command(console::Acquire{}, kT0);
    CHECK(c.outgoing(kT0)->autoZoom == rig::kWideShare);
}

TEST_CASE("status shows auto-zoom") {
    Controller c = connected();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    CHECK(c.command(console::Status{}, kT0).at(2) == "auto-zoom: wide");
}

// --- Look and zoom keys (issue #31, ADR 0012)

TEST_CASE("look left without a target turns the held view left") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookLeft);
    CHECK(sentView(c).headingDeg == doctest::Approx(269 - app::kLookStepDeg));
}

TEST_CASE("look right without a target turns the held view right") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookRight);
    CHECK(sentView(c).headingDeg == doctest::Approx(269 + app::kLookStepDeg));
}

TEST_CASE("look up without a target tilts the held view up") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookUp);
    CHECK(sentView(c).pitchDeg == doctest::Approx(-5 + app::kLookStepDeg));
}

TEST_CASE("look down without a target tilts the held view down") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookDown);
    CHECK(sentView(c).pitchDeg == doctest::Approx(-5 - app::kLookStepDeg));
}

TEST_CASE("looking right past north wraps the heading") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookRight, 50);
    CHECK(sentView(c).headingDeg == doctest::Approx(269 + 50 * app::kLookStepDeg - 360));
}

TEST_CASE("looking left past north wraps the heading") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookLeft, 150);
    CHECK(sentView(c).headingDeg == doctest::Approx(269 - 150 * app::kLookStepDeg + 360));
}

TEST_CASE("looking up stops at straight up") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookUp, 60);
    CHECK(sentView(c).pitchDeg == doctest::Approx(90));
}

TEST_CASE("zoom in without a target zooms the held view") {
    Controller c = holding();
    pressed(c, &protocol::Keys::zoomIn);
    CHECK(sentView(c).zoom == doctest::Approx(2 * app::kZoomStep));
}

TEST_CASE("zoom out without a target widens the held view") {
    Controller c = holding();
    pressed(c, &protocol::Keys::zoomOut);
    CHECK(sentView(c).zoom == doctest::Approx(2 / app::kZoomStep));
}

TEST_CASE("zooming out stops at the widest view") {
    Controller c = holding();
    pressed(c, &protocol::Keys::zoomOut, 20);
    CHECK(sentView(c).zoom == doctest::Approx(app::kMinViewZoom));
}

TEST_CASE("zooming in stops at the rig's top zoom") {
    Controller c = holding();
    pressed(c, &protocol::Keys::zoomIn, 60);
    CHECK(sentView(c).zoom == doctest::Approx(rig::kMaxAutoZoom));
}

TEST_CASE("every press counted since the last report is applied") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookLeft, 3);
    CHECK(sentView(c).headingDeg == doctest::Approx(269 - 3 * app::kLookStepDeg));
}

TEST_CASE("a count already applied is not applied again") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookLeft, 1);
    pressed(c, &protocol::Keys::lookLeft, 1);
    CHECK(sentView(c).headingDeg == doctest::Approx(269 - app::kLookStepDeg));
}

TEST_CASE("a count lower than the last is a new baseline") {
    Controller c = holding();
    pressed(c, &protocol::Keys::lookLeft, 3);
    pressed(c, &protocol::Keys::lookLeft, 1);
    pressed(c, &protocol::Keys::lookLeft, 2);
    CHECK(sentView(c).headingDeg == doctest::Approx(269 - 4 * app::kLookStepDeg));
}

TEST_CASE("presses counted before the camera is held are not applied") {
    Controller c = connected();
    protocol::Keys keys{};
    keys.lookLeft = 1;
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt, std::nullopt, keys), kT0);
    c.command(console::Acquire{}, kT0);
    c.received(report(protocol::CameraHold::HELD, 1, sentSeq(c, kT0), std::nullopt, keys), kT0);
    CHECK(sentView(c).headingDeg == doctest::Approx(269));
}

TEST_CASE("presses while the camera is free don't turn a view already placed") {
    Controller c = connected();
    c.command(console::Position{51.15, -0.18, 100}, kT0);
    protocol::Keys keys{};
    keys.lookLeft = 1;
    c.received(report(protocol::CameraHold::FREE, 0, std::nullopt, std::nullopt, keys), kT0);
    CHECK(sentView(c).headingDeg == doctest::Approx(269));
}

TEST_CASE("a press sends a new intent") {
    Controller c = following();
    c.outgoing(kT0);
    pressed(c, &protocol::Keys::lookLeft);
    CHECK(c.outgoing(kT0).has_value());
}

TEST_CASE("look left while following moves the target right on screen") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft);
    CHECK(c.outgoing(kT0)->nudge.rightShare == doctest::Approx(app::kNudgeStep));
}

TEST_CASE("look right while following moves the target left on screen") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookRight);
    CHECK(c.outgoing(kT0)->nudge.rightShare == doctest::Approx(-app::kNudgeStep));
}

TEST_CASE("look up while following moves the target down on screen") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookUp);
    CHECK(c.outgoing(kT0)->nudge.upShare == doctest::Approx(-app::kNudgeStep));
}

TEST_CASE("look down while following moves the target up on screen") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookDown);
    CHECK(c.outgoing(kT0)->nudge.upShare == doctest::Approx(app::kNudgeStep));
}

TEST_CASE("the nudge stops with the aircraft at the view's edge") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft, 40);
    CHECK(c.outgoing(kT0)->nudge.rightShare == doctest::Approx(0.5));
}

TEST_CASE("a nudge held at the view's edge comes back with the first press the other way") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft, 40);
    protocol::Keys keys{};
    keys.lookLeft = 40;
    keys.lookRight = 1;
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt, std::nullopt, keys), kT0);
    CHECK(c.outgoing(kT0)->nudge.rightShare == doctest::Approx(0.5 - app::kNudgeStep));
}

TEST_CASE("look keys while following leave the held view alone") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft);
    CHECK(sentView(c).headingDeg == doctest::Approx(269));
}

// A report from the held camera following EZY41PR, shown at `zoom`, with `count` presses of `key`.
Lines pressedAtZoom(Controller& c, std::int64_t protocol::Keys::*key, double zoom, std::int64_t count = 1) {
    protocol::Keys keys{};
    keys.*key = count;
    return c.received(
        report(protocol::CameraHold::HELD, 1, std::nullopt,
               target("EZY41PR", protocol::TargetState::TRACKING, 2300, std::nullopt, std::nullopt, zoom),
               keys),
        kT0);
}

TEST_CASE("a zoom key while following with auto-zoom turns auto-zoom off") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    pressedAtZoom(c, &protocol::Keys::zoomOut, 20);
    CHECK_FALSE(c.outgoing(kT0)->autoZoom.has_value());
}

TEST_CASE("zoom out while following with auto-zoom zooms out from the zoom shown") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    pressedAtZoom(c, &protocol::Keys::zoomOut, 20);
    CHECK(sentView(c).zoom == doctest::Approx(20 / app::kZoomStep));
}

TEST_CASE("zoom in while following with auto-zoom zooms in from the zoom shown") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    pressedAtZoom(c, &protocol::Keys::zoomIn, 20);
    CHECK(sentView(c).zoom == doctest::Approx(20 * app::kZoomStep));
}

TEST_CASE("a zoom key taking over from auto-zoom says how to give it back") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    CHECK(pressedAtZoom(c, &protocol::Keys::zoomOut, 20) ==
          Lines{"auto-zoom off: the zoom keys have the zoom; autozoom spotter gives it back"});
}

TEST_CASE("a zoom key taking over from auto-zoom before a zoom is shown zooms from the view's") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    pressed(c, &protocol::Keys::zoomIn);
    CHECK(sentView(c).zoom == doctest::Approx(2 * app::kZoomStep));
}

TEST_CASE("a zoom key in a report without the target zooms from the zoom last shown") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Spotter}, kT0);
    pressedAtZoom(c, &protocol::Keys::lookLeft, 20);
    protocol::Keys keys{};
    keys.lookLeft = 1;
    keys.zoomOut = 1;
    c.received(report(protocol::CameraHold::HELD, 1, std::nullopt, std::nullopt, keys), kT0);
    CHECK(sentView(c).zoom == doctest::Approx(20 / app::kZoomStep));
}

TEST_CASE("a look key while following with auto-zoom leaves auto-zoom on") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    pressedAtZoom(c, &protocol::Keys::lookLeft, 20);
    CHECK(c.outgoing(kT0)->autoZoom == doctest::Approx(rig::kWideShare));
}

TEST_CASE("zoom in while following without auto-zoom zooms the held view") {
    Controller c = following();
    pressed(c, &protocol::Keys::zoomIn);
    CHECK(sentView(c).zoom == doctest::Approx(2 * app::kZoomStep));
}

TEST_CASE("the nudge is kept for the next target") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft);
    c.command(trackCmd("BAW31A"), kT0);
    CHECK(c.outgoing(kT0)->nudge.rightShare == doctest::Approx(app::kNudgeStep));
}

TEST_CASE("reset centres the target") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft);
    c.command(console::Reset{}, kT0);
    CHECK(c.outgoing(kT0)->nudge.rightShare == 0);
}

TEST_CASE("reset centres a nudge up or down") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookUp);
    c.command(console::Reset{}, kT0);
    CHECK(c.outgoing(kT0)->nudge.upShare == 0);
}

TEST_CASE("reset says what it did") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft);
    CHECK(c.command(console::Reset{}, kT0) == Lines{"framing reset: centred"});
}

TEST_CASE("reset with nothing to undo says so") {
    Controller c = following();
    CHECK(c.command(console::Reset{}, kT0) == Lines{"framing already centred"});
}

TEST_CASE("status shows the nudge") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookLeft, 2);
    pressed(c, &protocol::Keys::lookDown, 1);
    CHECK(c.command(console::Status{}, kT0).at(4) == "framing: moved 4% of the width right, 2% up");
}

TEST_CASE("status shows the share auto-zoom fills") {
    Controller c = following();
    c.command(console::AutoZoom{console::AutoZoomMode::Wide}, kT0);
    CHECK(c.command(console::Status{}, kT0).at(4) == "framing: centred, wingspan fills 20% of the width");
}

TEST_CASE("status names the unit on a nudge up or down alone") {
    Controller c = following();
    pressed(c, &protocol::Keys::lookUp);
    CHECK(c.command(console::Status{}, kT0).at(4) == "framing: moved 2% of the width down");
}

// --- The label (ADR 0015)

TEST_CASE("the label is off until asked for") { CHECK_FALSE(following().label().has_value()); }

TEST_CASE("label on shows it on the aircraft followed") {
    Controller c = following();
    CHECK(c.command(console::Label{console::LabelMode::On}, kT0) ==
          Lines{"labels on: shown on the aircraft followed"});
    CHECK(c.label().value().card.callsign == "EZY41PR");
}

TEST_CASE("label off hides it") {
    Controller c = following();
    c.command(console::Label{console::LabelMode::On}, kT0);
    CHECK(c.command(console::Label{console::LabelMode::Off}, kT0) == Lines{"labels off"});
    CHECK_FALSE(c.label().has_value());
}

TEST_CASE("a label setting already set says so") {
    Controller c = following();
    CHECK(c.command(console::Label{console::LabelMode::Off}, kT0) == Lines{"labels already off"});
}

TEST_CASE("no label without an aircraft followed") {
    Controller c = holding();
    c.command(console::Label{console::LabelMode::On}, kT0);
    CHECK_FALSE(c.label().has_value());
}

TEST_CASE("no label once the camera is released") {
    Controller c = following();
    c.command(console::Label{console::LabelMode::On}, kT0);
    c.command(console::Release{}, kT0);
    CHECK_FALSE(c.label().has_value());
}

TEST_CASE("no label for an aircraft the sim doesn't show") {
    Controller c = following();
    c.command(console::Label{console::LabelMode::On}, kT0);
    c.received(report(protocol::CameraHold::HELD, 1, 2, target("EZY41PR", protocol::TargetState::NOT_FOUND)),
               kT0);
    CHECK_FALSE(c.label().has_value());
}

TEST_CASE("the label is where the sim shows the aircraft, and as big as the zoom shows it") {
    Controller c = following();
    c.command(console::Label{console::LabelMode::On}, kT0);
    // 36 m at 2 km and zoom 32: 0.45 of the view's width.
    auto shown = target("EZY41PR", protocol::TargetState::TRACKING, 2000, 36, "A20N", 32);
    shown.rightShare = 0.02;
    shown.upShare = 0.04;
    c.received(report(protocol::CameraHold::HELD, 1, 2, shown), kT0);
    const auto spot = c.label().value().spot;
    CHECK(spot.rightShare == doctest::Approx(0.02));
    CHECK(spot.upShare == doctest::Approx(0.04));
    CHECK(spot.spanShare == doctest::Approx(0.45));
}

TEST_CASE("no label for an aircraft behind the camera") {
    Controller c = following();
    c.command(console::Label{console::LabelMode::On}, kT0);
    auto behind = target("EZY41PR", protocol::TargetState::TRACKING, 2000);
    behind.rightShare.reset();
    behind.upShare.reset();
    c.received(report(protocol::CameraHold::HELD, 1, 2, behind), kT0);
    CHECK_FALSE(c.label().has_value());
}
