// The aircraft near the camera, in any direction, for the Stream Deck (ADR 0022).
#include <doctest/doctest.h>

#include <limits>

#include "spyglass/sim/neighbours.h"

using namespace spyglass;
using namespace std::chrono_literals;

namespace {

constexpr sim::NeighbourTuning kTuning{.stale = 5s, .leadSeconds = 0, .aimAboveSpan = 0};
constexpr rig::GeoPoint kCamera{51.47, -0.46, 100};
const sim::Clock::time_point kStart = sim::Clock::time_point{} + 1h;

rig::GeoPoint north(double metres) { return rig::fromEnu(kCamera, {0, metres, 0}); }

struct Around {
    sim::Neighbours n{kTuning};
    sim::Clock::time_point now = kStart;

    explicit Around(bool seen = false) {
        n.want(seen, sim::kNearFlyingM);
        frame();
        n.user(rig::fromEnu(kCamera, {5000, 0, 0}));
    }
    // The camera looks north.
    void frame() {
        n.at(now);
        rig::Shot shot{};
        shot.zoom = 1;
        n.framed(kCamera, shot, rig::kViewWidthPerRange);
    }
    void list(std::uint32_t id, const char* name, rig::GeoPoint at, double heading = 90) {
        n.listed(id, name, at, {"A320", 34}, heading);
    }
    std::vector<std::string> names() const {
        std::vector<std::string> out;
        for (const auto& a : n.around(60)) out.push_back(a.callsign);
        return out;
    }
};

using Names = std::vector<std::string>;

}  // namespace

TEST_CASE("aircraft behind the camera are near it too, the nearest first") {
    Around a;
    a.list(1, "BAW1", north(3000));
    a.list(2, "BAW2", north(-1000));
    CHECK(a.names() == Names{"BAW2", "BAW1"});
}

TEST_CASE("an aircraft that moves comes after one parked nearer") {
    Around a;
    a.list(1, "PARKED", north(200));
    a.list(2, "TAXIES", north(2000));
    a.now += 2s;
    a.n.at(a.now);
    a.list(1, "PARKED", north(200));
    a.list(2, "TAXIES", north(2020));
    CHECK(a.names() == Names{"PARKED", "TAXIES"});
}

TEST_CASE("the user's own aircraft and those far away aren't near") {
    Around a;
    a.list(1, "OWN1", rig::fromEnu(kCamera, {5000, 0, 0}));
    a.list(2, "FAR1", north(sim::kNearFlyingM + 500));
    CHECK(a.names().empty());
}

TEST_CASE("a heading that isn't known is left out") {
    Around a;
    a.list(1, "BAW1", north(500), std::numeric_limits<double>::quiet_NaN());
    CHECK_FALSE(a.n.around(60).at(0).headingDeg);
}

namespace {

// One aircraft at each of these heights in metres above the ground, 5 s apart; gives where it is in its
// flight.
std::optional<sim::Phase> after(std::initializer_list<double> heightsM) {
    Around a;
    for (const double height : heightsM) {
        auto at = north(9000);
        at.altM = 100 + height;
        a.now += 4s;
        a.frame();
        a.n.listed(1, "BAW1", at, {"A320", 34}, 90, height);
    }
    return a.n.around(60).at(0).phase;
}

}  // namespace

TEST_CASE("an aircraft is on stand, on approach or flying otherwise") {
    using enum sim::Phase;
    CHECK(after({3, 3}) == Stand);
    CHECK(after({900, 885}) == Approach);
    CHECK(after({900, 915}) == Flying);         // Taking off.
    CHECK(after({900, 900}) == Flying);         // Not known to be coming down.
    CHECK(after({3000, 2980}) == Flying);       // Too high to be near landing.
    CHECK(after({900, 885, 885}) == Approach);  // Levelled off on the way.
    CHECK(after({200, 185, 215}) == Flying);    // Went around.
    CHECK(after({40, 20, 3}) == Taxi);          // Landed.
    CHECK(after({30, 15, 3, 60}) == Flying);    // And took off again.
}

TEST_CASE("an aircraft on the ground taxies once it moves, until it has stood for some minutes") {
    Around a;
    // Listed there every 4 s for `time`; gives its phase at the end.
    const auto standAt = [&](double northM, sim::Clock::duration time) {
        for (const auto end = a.now + time; a.now < end;) {
            a.now += 4s;
            a.frame();
            a.n.listed(1, "BAW1", north(northM), {"A320", 34}, 90, 3);
        }
        return a.n.around(60).at(0).phase;
    };
    CHECK(standAt(500, 4s) == sim::Phase::Stand);
    CHECK(standAt(500 + sim::kActiveM + 1, 4s) == sim::Phase::Taxi);
    CHECK(standAt(500 + sim::kActiveM + 1, sim::kActiveFor - 8s) == sim::Phase::Taxi);
    CHECK(standAt(500 + sim::kActiveM + 1, 12s) == sim::Phase::Stand);
}

TEST_CASE("an aircraft faster than 30 kt on the ground is departing, unless it has just landed") {
    using enum sim::Phase;
    Around a;
    double northM = 500;
    // Listed a second later, at this speed in knots and height in metres above the ground; gives its phase.
    const auto at = [&](double knots, double heightM) {
        a.now += 1s;
        a.frame();
        northM += knots * 1852 / 3600;
        a.n.listed(1, "BAW1", north(northM), {"A320", 34}, 90, heightM);
        return a.n.around(60).at(0).phase;
    };
    at(0, 3);
    at(20, 3);
    CHECK(at(20, 3) == Taxi);
    CHECK(at(28, 3) == Taxi);
    CHECK(at(33, 3) == Departing);
    CHECK(at(28, 3) == Departing);  // Not back and forth.
    CHECK(at(140, 3) == Departing);
    CHECK(at(150, 30) == Flying);
    CHECK(at(140, 3) == Approach);  // Landed, and still on the runway.
    CHECK(at(40, 3) == Approach);
    CHECK(at(20, 3) == Taxi);
    CHECK(at(40, 3) == Departing);
}

TEST_CASE("an aircraft whose height isn't known is in no phase") {
    Around a;
    a.list(1, "BAW1", north(500));
    CHECK_FALSE(a.n.around(60).at(0).phase);
}

TEST_CASE("aircraft on stand come after the others") {
    Around a;
    a.n.listed(1, "PARKED1", north(200), {"A320", 34}, 90, 3);
    a.n.listed(2, "PARKED2", north(100), {"A320", 34}, 90, 3);
    a.n.listed(3, "FLIES", north(9000), {"A320", 34}, 90, 600);
    CHECK(a.names() == Names{"FLIES", "PARKED2", "PARKED1"});
}

TEST_CASE("the followed aircraft's phase is known beyond the distance the others are listed to") {
    Around a;
    a.n.listed(1, "FAR1", north(13 * 1852), {"A320", 34}, 90, 2500);
    CHECK(a.names().empty());
    CHECK(a.n.phaseOf("FAR1") == sim::Phase::Flying);
    CHECK_FALSE(a.n.phaseOf("BAW1"));
}

TEST_CASE("a fast aircraft whose height isn't known is flying") {
    Around a;
    a.list(1, "BAW1", north(500));
    a.now += 1s;
    a.n.at(a.now);
    a.list(1, "BAW1", north(600));
    CHECK(a.n.around(60).at(0).phase == sim::Phase::Flying);
}

TEST_CASE("a listing reaches the followed aircraft") {
    Around a;
    const auto near = a.n.scanRadiusM();
    a.n.reach(1000);
    CHECK(a.n.scanRadiusM() == near);
    a.n.reach(2 * sim::kNearFlyingM);
    CHECK(a.n.scanRadiusM() > near + sim::kNearFlyingM);
}

TEST_CASE("no aircraft is followed every frame only to list those near") {
    Around listing;
    listing.list(1, "BAW1", north(500));
    CHECK(listing.n.followed().empty());
    CHECK(listing.n.seen(std::nullopt).empty());
    Around both(true);
    both.list(1, "BAW1", north(500));
    CHECK(both.n.followed().size() == 1);
}
