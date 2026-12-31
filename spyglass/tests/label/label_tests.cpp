// The label on the followed aircraft: its names, its text and where it goes (ADR 0015).
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <limits>
#include <string>

#include "spyglass/label/label.h"
#include "spyglass/label/sun.h"

using namespace spyglass::label;

namespace {

constexpr Pixels kPicture{2560, 1440};
constexpr Pixels kCard{400, 220};

Card thy() { return cardFor({"THY1995", "LTFM", "EGCC", "B38M"}, 5 * 1852.0); }

std::optional<Placement> placed(const Spot& spot) { return place(spot, kPicture, kPicture.x, kCard); }

}  // namespace

TEST_CASE("a listed airport has its IATA code and city") {
    CHECK(airportOf("EGCC") == Airport{"MAN", "Manchester"});
}
TEST_CASE("the first and last airports are found") {
    CHECK_FALSE(airportOf("AGGH").city.empty());
    CHECK_FALSE(airportOf("ZYTX").city.empty());
}
TEST_CASE("an airport not listed is its own code") { CHECK(airportOf("ZZZZ") == Airport{"ZZZZ", ""}); }

TEST_CASE("the airline comes from the callsign") { CHECK(airlineOf("THY1995") == "Turkish Airlines"); }
TEST_CASE("a callsign with letters after its number has its airline") {
    CHECK(airlineOf("BAW31A") == "British Airways");
}
TEST_CASE("a registration has no airline") { CHECK_FALSE(airlineOf("BAWXY").has_value()); }
TEST_CASE("a short callsign has no airline") { CHECK_FALSE(airlineOf("BAW").has_value()); }
TEST_CASE("a virtual airline has its name") {
    CHECK(airlineOf("VCP613") == "Alpaca Airways");
    CHECK(airlineOf("BVX21") == "Osprey Airways");
    CHECK(airlineOf("OAI102") == "Ostend Air");
    CHECK(airlineOf("OST102") == "Ostend Air");
}
TEST_CASE("an airline not listed is left out") { CHECK_FALSE(airlineOf("QQQ12").has_value()); }

TEST_CASE("the airline's code is upper case") { CHECK(airlineCodeOf("thy1995") == "THY"); }
TEST_CASE("a registration has no airline code") { CHECK_FALSE(airlineCodeOf("GABCD").has_value()); }
TEST_CASE("an airline not listed still has its code") { CHECK(airlineCodeOf("QQQ12") == "QQQ"); }

TEST_CASE("a card has the route, aircraft and distance") {
    CHECK(thy() == Card{"THY1995", "THY", "Turkish Airlines", Airport{"IST", "Istanbul"},
                        Airport{"MAN", "Manchester"}, "B38M", "", "5.0 nm away"});
}
TEST_CASE("a card without a flight plan has no route") {
    const Card card = cardFor({"GABCD", "", "", ""}, 1852);
    CHECK_FALSE(card.origin.has_value());
    CHECK_FALSE(card.destination.has_value());
    CHECK(card.aircraft.empty());
}
TEST_CASE("a distance of 10 nm and over is whole") {
    CHECK(cardFor({"THY1995", "", "", ""}, 9.96 * 1852).distance == "10 nm away");
}

TEST_CASE("the card goes under the aircraft, centred on it") {
    // 1280, 720 is the middle; 0.2 of a 1280-pixel span and 12 pixels down.
    CHECK(placed({0, 0, 0.5}) == Placement{{1080, 720 + 256 + 12}, true, 200});
}
TEST_CASE("the card follows an aircraft moved on screen") {
    CHECK(placed({0.1, 0.05, 0.5})->at == Pixels{1080 + 256, 720 - 128 + 256 + 12});
}
TEST_CASE("the card goes over an aircraft low in the picture") {
    const auto p = placed({0, -0.2, 0.2});
    CHECK_FALSE(p->below);
    CHECK(p->at.y == 720 + 512 - 102 - 12 - 220);
}
TEST_CASE("by the picture's edge the card stays inside and its pointer moves") {
    const auto p = placed({-0.48, 0, 0.1});
    CHECK(p->at.x == 0);
    CHECK(p->pointerX == 51);
}
TEST_CASE("the pointer stays off the card's corners") { CHECK(placed({0.5, 0, 0.1})->pointerX == 400 - 32); }
TEST_CASE("an aircraft that fills the picture still has its card inside") {
    CHECK(placed({0, 0, 50})->at.y == 1440 - 220);
}
TEST_CASE("an aircraft out of the picture has no card") { CHECK_FALSE(placed({0, 0.4, 0.1}).has_value()); }
TEST_CASE("a spot that isn't a number has no card") {
    CHECK_FALSE(placed({std::numeric_limits<double>::quiet_NaN(), 0, 0.1}).has_value());
    CHECK_FALSE(placed({0, 0, std::numeric_limits<double>::infinity()}).has_value());
}
TEST_CASE("a picture smaller than the card has it at the top left") {
    CHECK(place({}, {100, 100}, 100, kCard)->at == Pixels{0, 0});
}

TEST_CASE("the altitude is in feet, to the nearest 100, or 10 below 1,000") {
    const auto at = [](double feet) {
        return cardFor({"THY1995", "", "", ""}, 1852, feet * 0.3048).altitude;
    };
    CHECK(at(38'049) == "38,000 ft");
    CHECK(at(1'651) == "1,700 ft");
    CHECK(at(1'004) == "1,000 ft");
    CHECK(at(996) == "1,000 ft");
    CHECK(at(83) == "80 ft");
    CHECK(at(-11) == "-10 ft");
}
TEST_CASE("an altitude not known or not a height is left out") {
    CHECK(cardFor({"THY1995", "", "", ""}, 1852).altitude.empty());
    CHECK(cardFor({"THY1995", "", "", ""}, 1852, std::numeric_limits<double>::quiet_NaN()).altitude.empty());
    CHECK(cardFor({"THY1995", "", "", ""}, 1852, 1e300).altitude.empty());
}

// --- Tags, for `label all`

namespace {

const Pixels kSmallPicture{1808, 1130};  // one unit a pixel
constexpr double kSmallView = 1808;

Tag tag(const char* callsign, double x, double y) {
    return tagFor({callsign, "EGLL", "OMDB", "A320"}, 100,
                  {(x - kSmallPicture.x / 2.0) / kSmallView, (kSmallPicture.y / 2.0 - y) / kSmallView, 0});
}

}  // namespace

TEST_CASE("a tag has the callsign, type, route and altitude") {
    const Tag t = tagFor({"BAW613", "EGLL", "OMDB", "A320"}, 884, {});
    CHECK(t.callsign == "BAW613");
    CHECK(t.aircraft == "A320");
    CHECK(t.route == "LHR - DXB");
    CHECK(t.altitude == "2,900 ft");
}
TEST_CASE("a tag says which end of the route isn't known, and nothing with neither") {
    CHECK(tagFor({"BAW613", "", "OMDB", ""}, 0, {}).route == "? - DXB");
    CHECK(tagFor({"BAW613", "", "", ""}, 0, {}).route.empty());
}
TEST_CASE("tags with room all go under their aircraft") {
    TagPlacer placer;
    const auto p =
        placer.place({tag("A1", 300, 300), tag("A2", 900, 300)}, kSmallPicture, kSmallView, std::nullopt, {});
    CHECK(p.at(0).value().below);
    CHECK(p.at(1).value().below);
    CHECK(p[1]->at.x == 900 - 85);
}
TEST_CASE("a tag that would cover a nearer one goes over its aircraft, or else is left out") {
    TagPlacer placer;
    const auto p = placer.place({tag("A1", 300, 300), tag("A2", 320, 310), tag("A3", 310, 305)},
                                kSmallPicture, kSmallView, std::nullopt, {});
    CHECK(p.at(0).value().below);
    CHECK_FALSE(p.at(1).value().below);
    CHECK_FALSE(p.at(2).has_value());
}
TEST_CASE("a tag keeps clear of the followed aircraft's card") {
    TagPlacer placer;
    const Placement card{.at = {200, 310}, .below = true, .pointerX = 100};
    const auto p = placer.place({tag("A1", 300, 300)}, kSmallPicture, kSmallView, card, {300, 110});
    CHECK_FALSE(p.at(0).value().below);
}
TEST_CASE("a tag out of the picture is left out") {
    TagPlacer placer;
    CHECK_FALSE(placer.place({tag("A1", -5, 300)}, kSmallPicture, kSmallView, std::nullopt, {}).at(0));
}
TEST_CASE("a tag shown stays while another only just touches it") {
    TagPlacer placer;
    const auto below = [&](double x2) {
        const auto p = placer.place({tag("A1", 300, 300), tag("A2", x2, 300)}, kSmallPicture, kSmallView,
                                    std::nullopt, {});
        return p.at(1).value().below;
    };
    CHECK(below(480));
    CHECK(below(465));        // 5 pixels over the first
    CHECK_FALSE(below(400));  // well over it
    CHECK_FALSE(below(465));  // and not back until it is clear
}
TEST_CASE("only the nearest aircraft have tags when there are very many") {
    TagPlacer placer;
    std::vector<Tag> tags;
    for (int i = 0; i < 100; ++i)
        tags.push_back(tag(("A" + std::to_string(i)).c_str(), 90 + 175 * (i % 10), 20 + 70 * (i / 10)));
    const auto p = placer.place(tags, kSmallPicture, kSmallView, std::nullopt, {});
    CHECK(std::ranges::count_if(p, [](const auto& t) { return t.has_value(); }) == kMostTags);
    CHECK(p.at(0));
    CHECK_FALSE(p.at(99));
}

// --- Day or night

TEST_CASE("the sun is where the almanac has it") {
    using namespace std::chrono;
    const auto at = [](sys_days day, seconds time) { return Utc{day + time}; };
    // Greenwich at noon: 90 less the latitude, and the sun's tilt more or less.
    CHECK(sunElevationDeg(51.48, 0, at(2026y / 6 / 21, 12h)) == doctest::Approx(61.96).epsilon(0.005));
    CHECK(sunElevationDeg(51.48, 0, at(2026y / 12 / 21, 12h)) == doctest::Approx(15.08).epsilon(0.02));
    // Overhead on the equator at the equinox, and on the far side of the world straight down.
    CHECK(sunElevationDeg(0, 0, at(2026y / 3 / 20, 12h + 7min)) > 89);
    CHECK(sunElevationDeg(0, 180, at(2026y / 3 / 20, 12h + 7min)) < -89);
}
TEST_CASE("night falls some time after sunset") {
    using namespace std::chrono;
    // London on 27 December: sunset 15:57, the end of civil twilight 16:37.
    const auto night = [](seconds time) { return isNight(51.47, -0.46, sys_days{2026y / 12 / 27} + time); };
    CHECK_FALSE(night(16h));
    CHECK(night(16h + 37min));
    CHECK(night(7h));
    CHECK_FALSE(night(8h));
}
