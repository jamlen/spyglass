// Names for views by where the camera is at an airport.
#include <doctest/doctest.h>

#include <string>

#include "spyglass/session/runways.h"

using namespace spyglass::session;

namespace {

std::string at(const char* icao, double lat, double lon, double altM) {
    const auto name = placeName(*Icao::parse(icao), {lat, lon, altM});
    return name ? name->value() : "";
}

}  // namespace

TEST_CASE("a view by where aircraft land is the threshold's") {
    CHECK(at("EGLL", 51.4640, -0.4345, 28) == "27l-threshold");
    CHECK(at("EGLL", 51.4785, -0.4340, 28) == "27r-threshold");
}

TEST_CASE("a displaced threshold is where aircraft land, not where the runway starts") {
    // 09L's is 307 m in; this is 560 m in.
    CHECK(at("EGLL", 51.4785, -0.4814, 28) == "09l-threshold");
}

TEST_CASE("a view beside a runway is named by the nearer end") {
    CHECK(at("EGLL", 51.4635, -0.4500, 28) == "27l-runway");
    CHECK(at("EGLL", 51.4635, -0.4700, 28) == "09r-runway");
}

TEST_CASE("a view short of a runway is its approach's, up to 5 km out") {
    CHECK(at("EGLL", 51.4645, -0.4200, 28) == "27l-approach");
    CHECK(at("EGLL", 51.4650, -0.3500, 28) == "");
}

TEST_CASE("a view from up high, away from the runways, is a tower's") {
    CHECK(at("EGLL", 51.4718, -0.4654, 115.7) == "tower");
    CHECK(at("EGCC", 53.361379, -2.271891, 124.9) == "tower");
    CHECK(at("EGKK", 51.154355, -0.183988, 106.1) == "tower");
}

TEST_CASE("a view from low down between the runways, or from too high, has no name") {
    CHECK(at("EGLL", 51.4718, -0.4654, 28) == "");
    CHECK(at("EGLL", 51.4718, -0.4654, 600) == "");
}

TEST_CASE("a view from up high right at a runway is the runway's") {
    CHECK(at("EGLL", 51.4640, -0.4345, 60) == "27l-threshold");
}

TEST_CASE("an airport whose runways aren't known gives no name") { CHECK(at("ZZZZ", 51, 0, 50) == ""); }

TEST_CASE("a name taken gets the next number free") {
    SavedViews saved;
    const Icao egll = *Icao::parse("EGLL");
    const ViewName tower = *ViewName::parse("tower");
    CHECK(saved.freeName(egll, tower) == tower);
    const View view = *View::make({51.4718, -0.4654, 115.7}, {90, 0}, 1);
    saved.save(egll, tower, view);
    saved.save(egll, *ViewName::parse("tower-2"), view);
    CHECK(saved.freeName(egll, tower).value() == "tower-3");
}
