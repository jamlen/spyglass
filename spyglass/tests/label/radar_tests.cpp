// The controller's label: what it says, and where its box and line go (ADR 0015 rule 14).
#include <doctest/doctest.h>

#include <chrono>
#include <limits>
#include <string>

#include "spyglass/label/radar.h"

using namespace spyglass::label;
using namespace std::chrono_literals;

namespace {

const Pixels kPicture{1808, 1130};  // one unit a pixel
constexpr double kView = 1808;
const Trends::Clock::time_point t0{1h};

RadarTag box(const char* callsign, double x, double y, bool followed = false, double spanShare = 0) {
    return radarTagFor({callsign, "", "", "A320"}, 1852, 100, Trend::Level,
                       {(x - kPicture.x / 2.0) / kView, (kPicture.y / 2.0 - y) / kView, spanShare}, followed);
}

bool covers(Pixels a, Pixels b) {
    const Pixels size = radarSize(kPicture.y);
    return std::abs(a.x - b.x) < size.x && std::abs(a.y - b.y) < size.y;
}

Trend trendAt(double feetAMinute) {
    Trends trends;
    for (int s = 0; s <= 4; ++s) trends.heard("A1", 1000 + feetAMinute * 0.3048 / 60 * s, t0 + s * 1s);
    return trends.of("A1");
}

}  // namespace

TEST_CASE("the box says what a controller needs") {
    Flight flight{"WIF2ZD", "ENBO", "ENVA", "DH8B"};
    flight.wake = "M";
    CHECK(radarTagFor(flight, 4.4 * 1852, 2900 * 0.3048, Trend::Descending, {}, true) ==
          RadarTag{"WIF2ZD", "M", "A029", Trend::Descending, "DH8B", "4.4", true, {}});
}
TEST_CASE("the altitude is in hundreds of feet, and left out when it isn't one") {
    const auto at = [](std::optional<double> altM) {
        return radarTagFor({"A1", "", "", ""}, 1, altM, Trend::Level, {}, false).altitude;
    };
    CHECK(at(-3) == "A000");
    CHECK(at(38'000 * 0.3048) == "A380");
    CHECK(at(std::nullopt).empty());
    CHECK(at(std::numeric_limits<double>::quiet_NaN()).empty());
    CHECK(at(1e300).empty());
}

TEST_CASE("an aircraft climbs or descends from 200 feet a minute") {
    CHECK(trendAt(250) == Trend::Climbing);
    CHECK(trendAt(-250) == Trend::Descending);
    CHECK(trendAt(150) == Trend::Level);
    CHECK(trendAt(-150) == Trend::Level);
}
TEST_CASE("an aircraft is level until it has been heard for a while") {
    Trends trends;
    CHECK(trends.of("A1") == Trend::Level);
    trends.heard("A1", 0, t0);
    trends.heard("A1", 100, t0 + kTrendOver - 1ms);
    CHECK(trends.of("A1") == Trend::Level);
    trends.heard("A1", 100, t0 + kTrendOver);
    CHECK(trends.of("A1") == Trend::Climbing);
}
TEST_CASE("an aircraft not heard for long starts again") {
    Trends trends;
    trends.heard("A1", 0, t0);
    trends.heard("A1", 100, t0 + kTrendOver);
    trends.heard("A1", 900, t0 + kTrendOver + kTrendForget + 1s);
    CHECK(trends.of("A1") == Trend::Level);
}

TEST_CASE("the box goes above the aircraft to the left, with a line to it") {
    RadarPlacer placer;
    const auto p = placer.place({box("A1", 900, 600)}, kPicture, kView).at(0).value();
    CHECK(p.from == Pixels{900 - 40, 600 - 46});
    CHECK(p.to == Pixels{900 - 8, 600 - 10});
    CHECK(p.at == Pixels{p.from.x - 170, p.from.y - 85});
}
TEST_CASE("the box keeps clear of a large aircraft") {
    RadarPlacer placer;
    const auto p = placer.place({box("A1", 900, 600, true, 0.5)}, kPicture, kView).at(0).value();
    CHECK(p.at.y + 85 <= 600 - 0.2 * 0.5 * kView);
}
TEST_CASE("by the picture's edges the box goes to the side with room") {
    RadarPlacer placer;
    const auto at = [&](double x, double y) {
        return placer.place({box("A1", x, y)}, kPicture, kView).at(0).value().at;
    };
    CHECK(at(50, 600) == Pixels{50 + 40, 600 - 46 - 85});
    CHECK(at(50, 20) == Pixels{50 + 40, 20 + 46});
}
TEST_CASE("a box that would cover a nearer one goes to another side, or else is left out") {
    RadarPlacer placer;
    const std::vector<RadarTag> tags{box("A1", 900, 600), box("A2", 905, 600), box("A3", 895, 600),
                                     box("A4", 900, 605), box("A5", 900, 595)};
    const auto p = placer.place(tags, kPicture, kView);
    for (std::size_t i = 0; i < 4; ++i)
        for (std::size_t j = 0; j < i; ++j) CHECK_FALSE(covers(p.at(i).value().at, p.at(j).value().at));
    CHECK_FALSE(p.at(4).has_value());
}
TEST_CASE("the aircraft followed has its box even with no room beside it") {
    RadarPlacer placer;
    const auto p = placer.place({box("A1", 900, 600, true, 5)}, kPicture, kView).at(0).value();
    CHECK(p.at == Pixels{0, 0});
    CHECK_FALSE(placer.place({box("A1", 900, 600, false, 5)}, kPicture, kView).at(0));
}
TEST_CASE("an aircraft out of the picture, or nowhere, has no box") {
    RadarPlacer placer;
    CHECK_FALSE(placer.place({box("A1", -5, 300, true)}, kPicture, kView).at(0));
    CHECK_FALSE(
        placer.place({box("A1", std::numeric_limits<double>::quiet_NaN(), 300, true)}, kPicture, kView)
            .at(0));
    CHECK_FALSE(
        placer.place({box("A1", 900, 300, true, std::numeric_limits<double>::quiet_NaN())}, kPicture, kView)
            .at(0));
}
TEST_CASE("a box keeps its side while another only just touches it") {
    RadarPlacer placer;
    const auto left = [&](double x2) {
        const auto p = placer.place({box("A1", 600, 600), box("A2", x2, 600)}, kPicture, kView);
        return p.at(1).value().at.x < x2;
    };
    CHECK(left(780));
    CHECK(left(765));        // 5 pixels over the first
    CHECK_FALSE(left(700));  // well over it
    CHECK_FALSE(left(780));  // and not back while there is room where it is
}
