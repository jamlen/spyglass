// A sim's camera, cleaned up to what the view schema allows.
#include <doctest/doctest.h>

#include "spyglass/sim/report.h"

using namespace spyglass;

TEST_CASE("a negative heading is wrapped") {
    CHECK(sim::wireView({51, 0, 100}, -90, 0, 1).headingDeg == doctest::Approx(270));
}

TEST_CASE("a heading past 360 is wrapped") {
    CHECK(sim::wireView({51, 0, 100}, 450, 0, 1).headingDeg == doctest::Approx(90));
}

TEST_CASE("a heading of 360 is 0") { CHECK(sim::wireView({51, 0, 100}, 360, 0, 1).headingDeg == 0); }

TEST_CASE("a heading just under 0 stays under 360") {
    CHECK(sim::wireView({51, 0, 100}, -1e-15, 0, 1).headingDeg < 360);
}

TEST_CASE("a pitch past straight up is held at 90") {
    CHECK(sim::wireView({51, 0, 100}, 0, 95, 1).pitchDeg == 90);
}

TEST_CASE("a pitch past straight down is held at -90") {
    CHECK(sim::wireView({51, 0, 100}, 0, -95, 1).pitchDeg == -90);
}

TEST_CASE("a zoom of 0 is taken as 1") { CHECK(sim::wireView({51, 0, 100}, 0, 0, 0).zoom == 1); }

TEST_CASE("the view keeps the sim's position") {
    CHECK(sim::wireView({51.47, -0.45, 80}, 0, 0, 1).lonDeg == doctest::Approx(-0.45));
}
