// Which aircraft the camera goes to as they transmit (ADR 0023).
#include <doctest/doctest.h>

#include "spyglass/session/voices.h"

using namespace spyglass;
using namespace std::chrono_literals;
using session::Voices;

namespace {

const Voices::Clock::time_point kStart = Voices::Clock::time_point{} + 1h;
constexpr std::int64_t kTower = 118505000;
constexpr std::int64_t kGround = 121905000;

rig::Callsign cs(const char* text) { return *rig::Callsign::parse(text); }

struct Radio {
    Voices voices;
    std::optional<rig::Callsign> following;

    void begins(const char* who, Voices::Clock::duration at, std::int64_t on = kTower) {
        voices.heard({cs(who), on, true}, kStart + at);
    }
    void ends(const char* who, Voices::Clock::duration at, std::int64_t on = kTower) {
        voices.heard({cs(who), on, false}, kStart + at);
    }
    // Where the camera goes, or "" if it stays.
    std::string goes(Voices::Clock::duration at, const char* hidden = "NONE") {
        const auto next =
            voices.next(following, [&](const rig::Callsign& c) { return c != cs(hidden); }, kStart + at);
        if (next) following = next;
        return next ? next->value() : "";
    }
};

}  // namespace

TEST_CASE("the camera goes to an aircraft as soon as it transmits, and stays when it has finished") {
    Radio r;
    CHECK(r.goes(0s) == "");
    r.begins("BAW1", 0s);
    CHECK(r.goes(0s) == "BAW1");
    r.ends("BAW1", 2s);
    CHECK(r.goes(10s) == "");
}

TEST_CASE("the camera stays four seconds, then goes to one that is still transmitting") {
    Radio r;
    r.begins("BAW1", 0s);
    r.goes(0s);
    r.ends("BAW1", 1s);
    r.begins("EZY2", 2s);
    CHECK(r.goes(3900ms) == "");
    CHECK(r.goes(4s) == "EZY2");
}

TEST_CASE("the camera never leaves an aircraft that is transmitting") {
    Radio r;
    r.begins("BAW1", 0s);
    r.goes(0s);
    r.begins("EZY2", 5s);
    CHECK(r.goes(10s) == "");
    r.ends("BAW1", 11s);
    CHECK(r.goes(11s) == "EZY2");
}

TEST_CASE("a call that ended while the camera had to stay is still gone to, for three seconds") {
    Radio r;
    r.begins("BAW1", 0s);
    r.goes(0s);
    r.begins("EZY2", 500ms);
    r.ends("BAW1", 1s);
    SUBCASE("in time") {
        r.ends("EZY2", 2s);
        CHECK(r.goes(4s) == "EZY2");
    }
    SUBCASE("too late") {
        r.ends("EZY2", 900ms);
        CHECK(r.goes(4s) == "");
    }
}

TEST_CASE("one still transmitting comes before one that has finished, then the latest") {
    Radio r;
    r.begins("BAW1", 0s);
    r.begins("EZY2", 1s);
    r.ends("EZY2", 2s);
    CHECK(r.goes(2s) == "BAW1");
    Radio both;
    both.begins("BAW1", 0s);
    both.begins("EZY2", 1s);
    CHECK(both.goes(2s) == "EZY2");
}

TEST_CASE("an aircraft that can't be seen is passed over") {
    Radio r;
    r.begins("BAW1", 0s);
    r.begins("EZY2", 1s);
    CHECK(r.goes(1s, "EZY2") == "BAW1");
    Radio alone;
    alone.begins("EZY2", 0s);
    CHECK(alone.goes(0s, "EZY2") == "");
}

TEST_CASE("one transmission on two coupled frequencies ends when both have") {
    Radio r;
    r.begins("BAW1", 0s, kTower);
    r.begins("BAW1", 0s, kGround);
    r.goes(0s);
    r.begins("EZY2", 4s);
    r.ends("BAW1", 5s, kTower);
    CHECK(r.goes(5s) == "");
    r.ends("BAW1", 6s, kGround);
    CHECK(r.goes(6s) == "EZY2");
}

TEST_CASE("a transmission whose end was missed stops counting after a minute") {
    Radio r;
    r.begins("BAW1", 0s);
    r.goes(0s);
    r.begins("EZY2", 58s);
    CHECK(r.goes(60s) == "");
    CHECK(r.goes(61s) == "EZY2");
}

TEST_CASE("a forgotten transmission doesn't bring the camera back, and the next one does") {
    Radio r;
    r.begins("BAW1", 0s);
    r.voices.forget();
    CHECK(r.goes(1s) == "");
    r.ends("BAW1", 2s);
    CHECK(r.goes(2s) == "");
    r.begins("BAW1", 3s);
    CHECK(r.goes(3s) == "BAW1");
}
