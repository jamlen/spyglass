// The app's side of the Stream Deck plugin's link: presses in, status out (ADR 0022).
#include <doctest/doctest.h>

#include "../support/app_fixtures.h"
#include "spyglass/app/controller.h"
#include "spyglass/link/link.h"

using namespace spyglass;
using namespace spyglass::testing;
using app::Clock;
using app::Controller;

namespace {

protocol::DeckRequest beats(bool nearby = true) {
    return {.command = std::nullopt,
            .nearby = nearby,
            .press = std::nullopt,
            .seq = 0,
            .type = protocol::DeckRequestType::DECK_REQUEST,
            .v = protocol::schema::kLinkVersion};
}

protocol::DeckRequest types(const char* command) {
    auto r = beats();
    r.command = command;
    return r;
}

protocol::DeckRequest presses(std::int64_t right, std::int64_t up, std::int64_t zoom) {
    auto r = beats();
    r.press = protocol::DeckPress{.lookRight = right, .lookUp = up, .zoomIn = zoom};
    return r;
}

protocol::DeckStatus statusNow(Controller& c, Clock::time_point now = kT0 + 1s) {
    return c.deckStatus(now).value();
}

}  // namespace

TEST_CASE("the Stream Deck's commands do what the same typed command does") {
    Controller c = holding();
    const auto shown = c.received(types("track BAW31A"), kT0);
    CHECK(shown.at(1) == "Stream Deck: track BAW31A");
    CHECK(c.outgoing(kT0)->target == "BAW31A");
    c.received(types("none"), kT0);
    CHECK_FALSE(c.outgoing(kT0)->target);
}

TEST_CASE("the Stream Deck can't close Spyglass, and a command that isn't one is refused") {
    Controller c = connected();
    CHECK(c.received(types("quit"), kT0).back().starts_with("[APP-DECK-QUIT]"));
    CHECK_FALSE(c.quitting());
    CHECK(c.received(types("fly away"), kT0).back().starts_with("[APP-DECK-COMMAND]"));
}

TEST_CASE("the Stream Deck's look and zoom presses act as the sim's keys do") {
    Controller c = holding();
    c.received(types("track BAW31A"), kT0);
    c.received(presses(2, -1, 0), kT0);
    // Looking right and down moves the aircraft left and up.
    const auto nudge = c.outgoing(kT0)->nudge;
    CHECK(nudge.rightShare == doctest::Approx(-2 * app::kNudgeStep));
    CHECK(nudge.upShare == doctest::Approx(app::kNudgeStep));
    CHECK(statusNow(c).moved);
    c.received(types("reset"), kT0);
    CHECK_FALSE(statusNow(c, kT0 + 2s).moved);
}

TEST_CASE("a zoom press turns auto-zoom off") {
    Controller c = holding();
    c.received(types("track BAW31A"), kT0);
    c.received(types("autozoom on"), kT0);
    c.received(presses(0, 0, 1), kT0);
    CHECK(statusNow(c).autoZoom == protocol::EsAutoZoom::OFF);
}

TEST_CASE("presses without the camera change nothing") {
    Controller c = connected();
    c.received(presses(1, 1, 1), kT0);
    CHECK_FALSE(statusNow(c).moved);
}

TEST_CASE("the Stream Deck is told what Spyglass follows and how far away it is") {
    Controller c = holding();
    CHECK_FALSE(c.deckStatus(kT0));  // Not heard yet.
    c.received(types("track BAW31A"), kT0);
    c.received(report(protocol::CameraHold::HELD, 1, sentSeq(c, kT0),
                      target("BAW31A", protocol::TargetState::TRACKING, 2300, std::nullopt, "A35K", 3.14)),
               kT0);
    const auto s = statusNow(c);
    CHECK(s.camera == protocol::BrowserCamera::HELD);
    CHECK(s.sim);
    REQUIRE(s.following);
    CHECK(s.following->callsign == "BAW31A");
    CHECK(s.following->aircraftType == "A35K");
    CHECK(s.following->distanceNm == doctest::Approx(1.2));
    CHECK(s.following->found);
    CHECK(s.zoom == doctest::Approx(3.1));
}

TEST_CASE("the Stream Deck is told where the followed aircraft is in its flight, though it isn't near") {
    Controller c = holding();
    c.received(types("track BAW31A"), kT0);
    auto t = target("BAW31A", protocol::TargetState::TRACKING, 13 * 1852, std::nullopt, "A35K", 3.14);
    t.phase = protocol::AircraftPhase::FLYING;
    c.received(report(protocol::CameraHold::HELD, 1, sentSeq(c, kT0), t), kT0);
    const auto s = statusNow(c);
    CHECK(s.nearby.empty());
    CHECK(s.following.value().phase == protocol::AircraftPhase::FLYING);
}

TEST_CASE("a status is sent on a change, and otherwise once a second") {
    Controller c = connected();
    c.received(beats(), kT0);
    CHECK(c.deckStatus(kT0));
    CHECK_FALSE(c.deckStatus(kT0 + 200ms));
    c.received(types("autozoom on"), kT0 + 300ms);
    CHECK(c.deckStatus(kT0 + 300ms)->seq == 1);
    CHECK_FALSE(c.deckStatus(kT0 + 1200ms));
    CHECK(c.deckStatus(kT0 + 1300ms));
}

TEST_CASE("the aircraft near the camera are asked for only while the Stream Deck shows them") {
    Controller c = holding();
    CHECK_FALSE(c.nearbyWanted());
    c.received(beats(true), kT0);
    c.tick(kT0);
    CHECK(c.nearbyWanted());
    CHECK(c.outgoing(kT0)->nearbyNm == 10);
    c.received(beats(false), kT0);
    c.tick(kT0);
    CHECK_FALSE(c.outgoing(kT0)->nearbyNm);
}

TEST_CASE("the aircraft near the camera are passed on in the sim's order") {
    Controller c = holding();
    c.received(beats(), kT0);
    c.tick(kT0);
    c.received(nearbyAre({{.aircraftType = "A20N",
                           .callsign = "EZY82KP",
                           .headingDeg = 358,
                           .phase = protocol::AircraftPhase::APPROACH,
                           .rangeM = 1852},
                          {.aircraftType = std::nullopt,
                           .callsign = "GABCD",
                           .headingDeg = std::nullopt,
                           .phase = std::nullopt,
                           .rangeM = 900},
                          // On the window's map, but too far for a key.
                          {.callsign = "FAR1", .rangeM = 11 * 1852}}));
    const auto s = statusNow(c);
    REQUIRE(s.nearby.size() == 2);
    CHECK(s.nearby[0].callsign == "EZY82KP");
    CHECK(s.nearby[0].distanceNm == doctest::Approx(1));
    CHECK(s.nearby[0].headingDeg == 0);
    CHECK_FALSE(s.nearby[1].headingDeg);
    CHECK(s.nearby[0].phase == protocol::AircraftPhase::APPROACH);
    CHECK_FALSE(s.nearby[1].phase);
}

TEST_CASE("the Stream Deck is given no airport while the camera is far from every saved view") {
    Controller c = holding();
    c.load({{{std::nullopt, "EGCC", {{"tower", {124.9, 240, 53.361379, -2.271891, -3, 4}}}}},
            std::nullopt,
            std::nullopt,
            std::nullopt,
            std::nullopt});
    c.received(types("acquire EGCC tower"), kT0);
    CHECK(statusNow(c).airport == "EGCC");
    // Taken again from the sim's own view, at EGKK: EGCC is still the last one named.
    c.received(types("release"), kT0);
    c.received(types("acquire"), kT0);
    CHECK_FALSE(c.deckStatus(kT0 + 2s)->airport);
}

TEST_CASE("the Stream Deck's airport is the one with views near the camera, whichever was named last") {
    Controller c = holding();
    c.load({{{std::nullopt, "EGCC", {{"tower", {124.9, 240, 53.361379, -2.271891, -3, 4}}}},
             {std::nullopt, "EGKK", {{"park", {80, 90, 51.16, -0.17, 0, 1.5}}}}},
            std::nullopt,
            std::nullopt,
            std::nullopt,
            std::nullopt});
    c.received(types("position list EGCC"), kT0);
    c.received(types("acquire EGCC tower"), kT0);
    c.received(types("release"), kT0);
    c.received(types("acquire"), kT0);
    CHECK(statusNow(c).airport == "EGKK");
}

TEST_CASE("a Stream Deck that goes quiet is told nothing more, and its aircraft stays") {
    Controller c = holding();
    c.received(types("track BAW31A"), kT0);
    c.received(report(protocol::CameraHold::HELD, 1, sentSeq(c, kT0)), kT0 + 4s);
    c.tick(kT0 + 4s);
    CHECK_FALSE(c.deckStatus(kT0 + 4s));
    CHECK_FALSE(c.nearbyWanted());
    CHECK(c.outgoing(kT0 + 4s)->target == "BAW31A");
}

TEST_CASE("a Stream Deck and a Stream Dock can be used at once") {
    Controller c = holding();
    c.received(beats(true), kT0);
    CHECK(c.received(beats(false), kT0, app::DeckKind::StreamDock).at(0) == "Stream Dock connected");
    CHECK(c.nearbyWanted());  // The one that shows no aircraft doesn't speak for the other.
    c.deckClosed(app::DeckKind::StreamDeck);
    CHECK_FALSE(c.nearbyWanted());
    CHECK(c.deckStatus(kT0 + 1s));
    c.deckClosed(app::DeckKind::StreamDock);
    CHECK_FALSE(c.deckStatus(kT0 + 2s));
}

TEST_CASE("the Stream Deck's messages are checked against their schemas") {
    const auto good = link::parseDeckRequest(
        R"({"v":2,"type":"deckRequest","seq":3,"nearby":true,"command":"acquire","press":null})");
    REQUIRE(std::holds_alternative<protocol::DeckRequest>(good));
    CHECK(std::get<protocol::DeckRequest>(good).command == "acquire");
    const auto old = link::parseDeckRequest(R"({"v":1})");
    CHECK(std::get<link::LinkError>(old).error == link::ParseError::Version);
    const auto bad = link::parseDeckRequest(R"({"v":2,"type":"deckRequest","seq":3})");
    CHECK(std::get<link::LinkError>(bad).error == link::ParseError::Schema);
}

TEST_CASE("the Stream Deck's Save view is named by where the camera is") {
    Controller c = connected();
    auto there = report(protocol::CameraHold::FREE, 0, std::nullopt);
    there.view = protocol::View{
        .altM = 28, .headingDeg = 270, .latDeg = 51.4640, .lonDeg = -0.4345, .pitchDeg = 0, .zoom = 1};
    c.received(there, kT0);
    CHECK(
        c.received(types("position save EGLL view-1"), kT0).back().starts_with("saved EGLL 27l-threshold:"));
    CHECK(c.received(types("position save EGLL view-1"), kT0)
              .back()
              .starts_with("saved EGLL 27l-threshold-2:"));
    // One typed is kept as it is, and so is the key's number where there is no better name.
    CHECK(
        c.command(console::SaveView{{session::Icao::parse("EGLL"), *session::ViewName::parse("view-1")}}, kT0)
            .back()
            .starts_with("saved EGLL view-1:"));
    there.view.latDeg = 51.3;
    c.received(there, kT0);
    CHECK(c.received(types("position save EGLL view-2"), kT0).back().starts_with("saved EGLL view-2:"));
}
