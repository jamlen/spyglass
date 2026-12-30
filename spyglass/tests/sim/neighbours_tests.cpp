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
        n.want(seen, true);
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
        for (const auto& a : n.around()) out.push_back(a.callsign);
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

TEST_CASE("an aircraft that moved lately comes before one parked nearer") {
    Around a;
    a.list(1, "PARKED", north(200));
    a.list(2, "TAXIES", north(2000));
    a.now += 2s;
    a.n.at(a.now);
    a.list(1, "PARKED", north(200));
    a.list(2, "TAXIES", north(2020));
    CHECK(a.names() == Names{"TAXIES", "PARKED"});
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
    CHECK_FALSE(a.n.around().at(0).headingDeg);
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
