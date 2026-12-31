// The camera follows whichever aircraft is transmitting (ADR 0023).
#include <doctest/doctest.h>

#include <algorithm>

#include "../support/app_fixtures.h"
#include "spyglass/app/controller.h"

using namespace spyglass;
using namespace spyglass::testing;
using app::Clock;
using app::Controller;

namespace {

protocol::NearbyAircraft aircraft(const char* callsign, double rangeM,
                                  std::optional<protocol::AircraftPhase> phase = std::nullopt) {
    return {.callsign = callsign, .phase = phase, .rangeM = rangeM};
}

// The sim's next report, with the aircraft near the camera: BAW1 and EZY2 close by.
Lines reports(Controller& c, Clock::time_point now) {
    const auto intent = c.outgoing(now);
    auto r = report(protocol::CameraHold::HELD, 1, intent ? intent->seq : 1000);
    if (intent && intent->target)
        r.target = target(intent->target->c_str(), protocol::TargetState::TRACKING, 2300);
    auto lines = c.received(r, now);
    c.received(nearbyAre({aircraft("BAW1", 1000), aircraft("EZY2", 2000), aircraft("DLH3", 15000),
                          aircraft("KLM4", 15000, protocol::AircraftPhase::APPROACH)}));
    return lines;
}

// Time passes with the sim still reporting: what the console shows of the voice.
Lines ticks(Controller& c, Clock::time_point now) {
    reports(c, now);
    return c.tick(now);
}

Controller listening() {
    Controller c = holding();
    c.command(console::Voice{true}, kT0);
    c.trackAudio(true);
    reports(c, kT0);
    return c;
}

void begins(Controller& c, const char* who, Clock::time_point now) {
    c.received(session::Transmission{*rig::Callsign::parse(who), 118505000, true}, now);
}
void ends(Controller& c, const char* who, Clock::time_point now) {
    c.received(session::Transmission{*rig::Callsign::parse(who), 118505000, false}, now);
}

std::optional<std::string> followed(Controller& c) {
    return c.intentFor(c.activeSim(), c.outgoing(kT0 + 1h).value()).target;
}

}  // namespace

TEST_CASE("voice is off until turned on, and then listens to TrackAudio") {
    Controller c = holding();
    CHECK_FALSE(c.voiceWanted());
    CHECK_FALSE(c.nearbyWanted());
    begins(c, "BAW1", kT0);
    reports(c, kT0);
    CHECK(c.tick(kT0).empty());
    CHECK(
        c.command(console::Voice{true}, kT0) ==
        Lines{"voice on: the camera goes to aircraft near it as they transmit, for at least 4 seconds each"});
    CHECK(c.voiceWanted());
    CHECK(c.nearbyWanted());
    CHECK(c.command(console::Voice{true}, kT0) == Lines{"voice already on, for at least 4 seconds each"});
}

TEST_CASE("the camera goes to the aircraft that transmits, which only the console says") {
    Controller c = listening();
    c.received(protocol::EsRequest{.requestId = 0, .seq = 0, .type = {}, .v = 2}, kT0);
    c.tick(kT0);
    c.esStatus(kT0);
    begins(c, "BAW1", kT0 + 100ms);
    CHECK(c.tick(kT0 + 100ms) == Lines{"Voice: BAW1"});
    CHECK(reports(c, kT0 + 200ms).empty());
    CHECK(c.esStatus(kT0 + 2s).value().following == "BAW1");
    CHECK(c.esStatus(kT0 + 4s).value().lines == Lines{});
}

TEST_CASE("voice goes no further than the range, except to an arrival") {
    Controller c = listening();
    for (const char* who : {"DLH3", "SWR9"}) {
        begins(c, who, kT0);
        CHECK(c.tick(kT0).empty());
    }
    begins(c, "KLM4", kT0);
    CHECK(c.tick(kT0) == Lines{"Voice: KLM4"});
}

TEST_CASE("an aircraft the user chooses keeps the camera until they stop following it") {
    Controller c = listening();
    CHECK(c.command(trackCmd("EZY2"), kT0) == Lines{"voice waits until you stop following EZY2"});
    begins(c, "BAW1", kT0 + 10s);
    ticks(c, kT0 + 10s);
    CHECK(followed(c) == "EZY2");
    SUBCASE("none, after which those already talking don't count") {
        c.command(console::ClearTarget{}, kT0 + 11s);
        ticks(c, kT0 + 11s);
        CHECK_FALSE(followed(c));
        ends(c, "BAW1", kT0 + 12s);
        begins(c, "BAW1", kT0 + 13s);
        CHECK(ticks(c, kT0 + 13s) == Lines{"Voice: BAW1"});
    }
    SUBCASE("voice on") {
        CHECK(c.command(console::Voice{true}, kT0 + 11s).at(0).starts_with("voice on"));
        CHECK(ticks(c, kT0 + 11s) == Lines{"Voice: BAW1"});
        begins(c, "EZY2", kT0 + 20s);
        ends(c, "BAW1", kT0 + 20s);
        CHECK(ticks(c, kT0 + 20s) == Lines{"Voice: EZY2"});
    }
}

TEST_CASE("choosing the aircraft the voice went to keeps the camera on it") {
    Controller c = listening();
    begins(c, "BAW1", kT0);
    ticks(c, kT0);
    ends(c, "BAW1", kT0 + 1s);
    CHECK(c.command(trackCmd("BAW1"), kT0 + 1s) ==
          Lines{"already following BAW1", "voice waits until you stop following BAW1"});
    begins(c, "EZY2", kT0 + 10s);
    ticks(c, kT0 + 10s);
    CHECK(followed(c) == "BAW1");
}

TEST_CASE("voice off keeps the aircraft, and no transmission moves the camera any more") {
    Controller c = listening();
    begins(c, "BAW1", kT0);
    ticks(c, kT0);
    CHECK(c.command(console::Voice{false}, kT0) == Lines{"voice off: the camera stays on BAW1"});
    begins(c, "EZY2", kT0 + 10s);
    ticks(c, kT0 + 10s);
    CHECK(followed(c) == "BAW1");
}

TEST_CASE("TrackAudio's coming and going is said once, and in the status") {
    Controller c = holding();
    c.command(console::Voice{true}, kT0);
    CHECK(c.trackAudio(std::nullopt).empty());
    CHECK(c.trackAudio(false) == Lines{"voice: TrackAudio isn't running on this PC: start it"});
    CHECK(c.trackAudio(false).empty());
    CHECK(c.trackAudio(true) == Lines{"voice: TrackAudio connected"});
    const auto status = c.command(console::Status{}, kT0);
    CHECK(std::ranges::find(status, "voice: on, for at least 4 seconds each, TrackAudio connected") !=
          status.end());
    CHECK(c.trackAudio(false) == Lines{"voice: TrackAudio closed: the camera stays where it is"});
}

TEST_CASE("voice from EuroScope is carried out") {
    Controller c = holding();
    const protocol::EsRequest request{
        .request = protocol::EsCommand{.kind = protocol::EsRequestKind::VOICE, .voice = true},
        .requestId = 5,
        .seq = 0,
        .type = {},
        .v = 2};
    CHECK(
        c.received(request, kT0) ==
        Lines{"EuroScope plugin connected", "EuroScope: voice on",
              "voice on: the camera goes to aircraft near it as they transmit, for at least 4 seconds each"});
}

TEST_CASE("the voice's list of aircraft isn't sent to a Stream Deck that didn't ask") {
    Controller c = listening();
    c.received(protocol::DeckRequest{.nearby = false, .seq = 0, .type = {}, .v = 2}, kT0);
    CHECK(c.deckStatus(kT0 + 1s).value().nearby.empty());
}

TEST_CASE("voice with a time turns it on, and is kept while it is off and for the next run") {
    Controller c = connected();
    CHECK(c.command(console::Voice{true, 10}, kT0) ==
          Lines{"voice on: once held, the camera goes to aircraft near it as they transmit, for at least 10 "
                "seconds each"});
    c.command(console::Voice{false}, kT0);
    Controller next = connected();
    next.load(c.viewsToSave().value());
    CHECK_FALSE(next.voiceWanted());
    next.command(console::Voice{true}, kT0);
    CHECK(next.command(console::Voice{true}, kT0) == Lines{"voice already on, for at least 10 seconds each"});
}

TEST_CASE("a new time for voice counts at once") {
    Controller c = listening();
    begins(c, "BAW1", kT0);
    ticks(c, kT0);
    c.command(console::Voice{true, 10}, kT0 + 1s);
    ends(c, "BAW1", kT0 + 2s);
    begins(c, "EZY2", kT0 + 3s);
    CHECK(ticks(c, kT0 + 9s).empty());
    CHECK(ticks(c, kT0 + 10s) == Lines{"Voice: EZY2"});
}

TEST_CASE("settings saved before voice's time could be set leave it at 4 seconds") {
    Controller c = connected();
    c.load({});
    CHECK(c.command(console::Voice{true, 4}, kT0).at(0).ends_with("for at least 4 seconds each"));
    CHECK_FALSE(c.viewsToSave());
}

// --- Through RDF

namespace {

Lines esSays(Controller& c, std::optional<std::vector<std::string>> transmitting, Clock::time_point now,
             app::EsPlugin from = 1) {
    return c.received(
        protocol::EsRequest{
            .requestId = 0, .seq = 0, .transmitting = std::move(transmitting), .type = {}, .v = 2},
        now, from);
}

// Voice on, without TrackAudio but with RDF in EuroScope.
Controller throughRdf() {
    Controller c = holding();
    esSays(c, Lines{}, kT0);
    c.command(console::Voice{true}, kT0);
    CHECK(c.trackAudio(false) ==
          Lines{"voice: TrackAudio isn't connected: listening through RDF in EuroScope"});
    reports(c, kT0);
    return c;
}

}  // namespace

TEST_CASE("without TrackAudio, the camera goes to those EuroScope hears through RDF") {
    Controller c = throughRdf();
    CHECK(esSays(c, Lines{"BAW1"}, kT0).empty());
    CHECK(ticks(c, kT0) == Lines{"Voice: BAW1"});
    esSays(c, Lines{"BAW1", "EZY2"}, kT0 + 5s);
    CHECK(ticks(c, kT0 + 5s).empty());
    esSays(c, Lines{"EZY2"}, kT0 + 6s);
    CHECK(ticks(c, kT0 + 6s) == Lines{"Voice: EZY2"});
}

TEST_CASE("the same list again starts no transmission") {
    Controller c = throughRdf();
    esSays(c, Lines{"BAW1"}, kT0);
    ticks(c, kT0);
    c.command(console::ClearTarget{}, kT0 + 1s);
    c.command(console::Voice{false}, kT0 + 1s);
    c.command(console::Voice{true}, kT0 + 1s);
    esSays(c, Lines{"BAW1"}, kT0 + 10s);
    CHECK(ticks(c, kT0 + 10s).empty());
}

TEST_CASE("an aircraft counts as finished once the EuroScope that heard it is gone") {
    Controller c = throughRdf();
    esSays(c, Lines{"BAW1"}, kT0);
    ticks(c, kT0);
    esSays(c, std::nullopt, kT0 + 4s, 2);
    const auto gone = ticks(c, kT0 + 6s);
    CHECK(std::ranges::find(gone, "voice: RDF has gone: the camera stays where it is") != gone.end());
    begins(c, "EZY2", kT0 + 6s);
    CHECK(ticks(c, kT0 + 6s) == Lines{"Voice: EZY2"});
}

TEST_CASE("where voice listens is said when it changes, and in the status") {
    Controller c = holding();
    c.command(console::Voice{true}, kT0);
    CHECK(c.trackAudio(false) == Lines{"voice: TrackAudio isn't running on this PC: start it"});
    esSays(c, std::nullopt, kT0);
    CHECK(esSays(c, Lines{}, kT0) ==
          Lines{"voice: TrackAudio isn't connected: listening through RDF in EuroScope"});
    CHECK(esSays(c, Lines{}, kT0).empty());
    CHECK(c.command(console::Status{}, kT0).back() ==
          "voice: on, for at least 4 seconds each, through RDF in EuroScope");
    CHECK(c.trackAudio(true) == Lines{"voice: TrackAudio connected"});
    CHECK(esSays(c, std::nullopt, kT0).empty());
    CHECK(c.trackAudio(false) == Lines{"voice: TrackAudio closed: the camera stays where it is"});
}
