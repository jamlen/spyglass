#include <doctest/doctest.h>

#include "spyglass/rig/geo.h"

using namespace spyglass::rig;

namespace {

// WGS-84: equatorial radius, and the meridian radius of curvature at the equator, a(1 - e²).
constexpr double kA = 6378137.0;
constexpr double kMeridianAtEquator = 6335439.327;
constexpr double kRadPerDeg = 3.14159265358979323846 / 180.0;

const GeoPoint kEgccTower{53.361379, -2.271891, 132.6};

}  // namespace

TEST_CASE("aiming north is heading 0") { CHECK(aimAt({0, 1000, 0}).headingDeg == doctest::Approx(0)); }

TEST_CASE("aiming east is heading 90") { CHECK(aimAt({1000, 0, 0}).headingDeg == doctest::Approx(90)); }

TEST_CASE("aiming south is heading 180") { CHECK(aimAt({0, -1000, 0}).headingDeg == doctest::Approx(180)); }

TEST_CASE("aiming west of north is heading 300, not -60") {
    CHECK(aimAt({-866.0254, 500, 0}).headingDeg == doctest::Approx(300));
}

TEST_CASE("aiming a hair west of north is under 360") { CHECK(aimAt({-1e-300, 1000, 0}).headingDeg < 360); }

TEST_CASE("a target as far above as away is pitch 45") {
    CHECK(aimAt({1000, 0, 1000}).pitchDeg == doctest::Approx(45));
}

TEST_CASE("pitch measures the whole horizontal distance") {
    CHECK(aimAt({600, 800, 1000}).pitchDeg == doctest::Approx(45));
}

TEST_CASE("a target below is negative pitch") {
    CHECK(aimAt({0, 1000, -1000}).pitchDeg == doctest::Approx(-45));
}

TEST_CASE("a target straight overhead is pitch 90") {
    CHECK(aimAt({0, 0, 1000}).pitchDeg == doctest::Approx(90));
}

TEST_CASE("one kilometre of latitude arc north on the equator is one kilometre north") {
    const Enu n = toEnu({0, 0, 0}, {1000 / kMeridianAtEquator / kRadPerDeg, 0, 0});
    CHECK(n.northM == doctest::Approx(1000).epsilon(1e-6));
}

TEST_CASE("one kilometre of longitude arc on the equator is one kilometre east") {
    const Enu e = toEnu({0, 0, 0}, {0, 1000 / kA / kRadPerDeg, 0});
    CHECK(e.eastM == doctest::Approx(1000).epsilon(1e-6));
}

TEST_CASE("altitude above the camera is up") {
    CHECK(toEnu(kEgccTower, {kEgccTower.latDeg, kEgccTower.lonDeg, 232.6}).upM == doctest::Approx(100));
}

TEST_CASE("a target 10 km away at the camera's altitude sits below the horizon by the earth's curve") {
    // d² / 2R at 10 km: about 7.85 m.
    const GeoPoint far = fromEnu(kEgccTower, {10000, 0, 0});
    const GeoPoint level{far.latDeg, far.lonDeg, kEgccTower.altM};
    CHECK(toEnu(kEgccTower, level).upM == doctest::Approx(-7.85).epsilon(0.01));
}

TEST_CASE("fromEnu undoes toEnu") {
    const Enu offset{-1234.5, 2345.6, -98.7};
    const Enu back = toEnu(kEgccTower, fromEnu(kEgccTower, offset));
    CHECK(back.eastM == doctest::Approx(offset.eastM).epsilon(1e-9));
    CHECK(back.northM == doctest::Approx(offset.northM).epsilon(1e-9));
    CHECK(back.upM == doctest::Approx(offset.upM).epsilon(1e-9));
}
