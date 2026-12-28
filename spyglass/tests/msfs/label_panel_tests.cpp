// What Spyglass tells the label panel in MSFS, and when (ADR 0015).
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "spyglass/msfs/label_panel.h"

using namespace spyglass;
using namespace std::chrono_literals;
using msfs::LabelPanel;
using nlohmann::json;

namespace {

const LabelPanel::Clock::time_point t0{1h};
constexpr const char* kOpen = R"({"width":2560,"height":1440})";

label::Label thy(double rightShare = 0) {
    return {label::cardFor({"THY1995", "LTFM", "EGCC", "B38M"}, 5 * 1852.0, 1000), {rightShare, 0, 0.2}};
}

LabelPanel opened() {
    LabelPanel panel;
    REQUIRE(panel.received(kOpen, t0));
    return panel;
}

}  // namespace

TEST_CASE("a panel not heard from is closed and is sent nothing") {
    LabelPanel panel;
    CHECK_FALSE(panel.open(t0));
    CHECK_FALSE(panel.next(thy(), {}, false, t0));
}
TEST_CASE("a panel is open while it keeps speaking") {
    LabelPanel panel = opened();
    CHECK(panel.open(t0 + msfs::kPanelQuiet - 1ms));
    CHECK_FALSE(panel.open(t0 + msfs::kPanelQuiet));
}
TEST_CASE("a panel that says it is closed is closed at once") {
    LabelPanel panel = opened();
    CHECK(panel.received(R"({"width":0,"height":0})", t0 + 1s));
    CHECK_FALSE(panel.open(t0 + 1s));
}
TEST_CASE("a message that isn't the panel's is refused") {
    LabelPanel panel;
    for (const char* bad : {"", "nonsense", "[]", "{}", R"({"width":2560})", R"({"width":"a","height":1})",
                            R"({"width":-1,"height":1440})", R"({"width":2560,"height":99999999999})"}) {
        CAPTURE(bad);
        CHECK_FALSE(panel.received(bad, t0));
        CHECK_FALSE(panel.open(t0));
    }
}
TEST_CASE("the panel is sent the card and where it goes") {
    LabelPanel panel = opened();
    const auto sent = panel.next(thy(), {}, false, t0);
    REQUIRE(sent);
    const json m = json::parse(*sent);
    const label::Pixels size = label::cardSize(thy().card, 1440);
    const auto at = label::place(thy().spot, {2560, 1440}, 1.6 * 1440, size);
    REQUIRE(at);
    CHECK(m["show"] == true);
    CHECK(m["x"] == at->at.x);
    CHECK(m["y"] == at->at.y);
    CHECK(m["width"] == size.x);
    CHECK(m["below"] == true);
    CHECK(m["pointerX"] == at->pointerX);
    CHECK(m["card"]["callsign"] == "THY1995");
    CHECK(m["card"]["airlineCode"] == "THY");
    CHECK(m["card"]["origin"]["code"] == "IST");
    CHECK(m["card"]["destination"]["city"] == "Manchester");
    CHECK(m["card"]["altitude"] == "3,300 ft");
    CHECK(m["card"]["distance"] == "5.0 nm away");
}
TEST_CASE("an airport not known is sent as null") {
    LabelPanel panel = opened();
    label::Label l{label::cardFor({"THY1995", "", "EGCC", "B38M"}, 1852.0), {}};
    CHECK(json::parse(*panel.next(l, {}, false, t0))["card"]["origin"].is_null());
}
TEST_CASE("the panel is told to hide the label when there is none or it is out of the picture") {
    LabelPanel panel = opened();
    CHECK(panel.next(std::nullopt, {}, false, t0) == R"({"show":false})");
    LabelPanel other = opened();
    CHECK(other.next(thy(0.9), {}, false, t0) == R"({"show":false})");
}
TEST_CASE("the panel is told of a change, but not too often, and is reminded") {
    LabelPanel panel = opened();
    CHECK(panel.next(thy(), {}, false, t0));
    CHECK_FALSE(panel.next(thy(0.1), {}, false, t0 + msfs::kLabelEvery - 1ms));
    CHECK(panel.next(thy(0.1), {}, false, t0 + msfs::kLabelEvery));
    CHECK_FALSE(panel.next(thy(0.1), {}, false, t0 + 500ms));
    CHECK(panel.next(thy(0.1), {}, false, t0 + msfs::kLabelEvery + msfs::kLabelResend));
}
TEST_CASE("a panel opened again is told straight away") {
    LabelPanel panel = opened();
    CHECK(panel.next(thy(), {}, false, t0));
    CHECK(panel.received(R"({"width":0,"height":0})", t0 + 10ms));
    CHECK(panel.received(kOpen, t0 + 20ms));
    CHECK(panel.next(thy(), {}, false, t0 + 20ms));
}
TEST_CASE("a name that isn't UTF-8 is still sent") {
    LabelPanel panel = opened();
    label::Label l = thy();
    l.card.aircraft = "Caf\xe9";
    CHECK(panel.next(l, {}, false, t0));
}
TEST_CASE("the card's size follows the picture's height and leaves out an unknown route") {
    const auto full = label::cardSize(thy().card, 1130);
    CHECK(full == label::Pixels{300, 110});
    const auto noRoute = label::cardSize(label::cardFor({"THY1995", "", "", "B38M"}, 1852.0), 1130);
    CHECK(noRoute == label::Pixels{300, 80});
}

TEST_CASE("the panel is sent the other aircraft's tags, with or without a card") {
    const std::vector<label::Tag> tags{label::tagFor({"BAW613", "EGLL", "OMDB", "A320"}, 884, {-0.2, 0.1, 0}),
                                       label::tagFor({"FAR1", "", "", ""}, 884, {0.9, 0, 0})};
    LabelPanel panel = opened();
    const json m = json::parse(*panel.next(std::nullopt, tags, false, t0));
    CHECK(m["show"] == false);
    REQUIRE(m["others"].size() == 1);
    const json& t = m["others"][0];
    CHECK(t["callsign"] == "BAW613");
    CHECK(t["aircraft"] == "A320");
    CHECK(t["route"] == "LHR - DXB");
    CHECK(t["altitude"] == "2,900 ft");
    CHECK(t["width"] == label::tagSize(1440).x);
    CHECK(t["below"] == true);
    LabelPanel other = opened();
    const json both = json::parse(*other.next(thy(), tags, false, t0));
    CHECK(both["show"] == true);
    CHECK(both["others"].size() == 1);
}
TEST_CASE("a picture full of tags fits in a message") {
    std::vector<label::Tag> tags;
    for (int i = 0; i < 100; ++i)
        tags.push_back(label::tagFor({"ABCDEF" + std::to_string(i), "EGLL", "OMDB", "B77W"}, 10'000,
                                     {-0.45 + 0.1 * (i % 10), 0.25 - 0.055 * (i / 10), 0}));
    LabelPanel panel = opened();
    const std::string sent = panel.next(thy(), tags, false, t0).value();
    CHECK(json::parse(sent)["others"].size() == label::kMostTags);
    // MSFS doesn't say how much CommBus takes at once; SimConnect's client data stops at 8 KB.
    CHECK(sent.size() < 8192);
}
TEST_CASE("the panel is told when the labels are dark") {
    LabelPanel panel = opened();
    CHECK(json::parse(*panel.next(thy(), {}, true, t0))["night"] == true);
    // A change of look alone is sent.
    const auto day = panel.next(thy(), {}, false, t0 + msfs::kLabelEvery);
    CHECK_FALSE(json::parse(day.value()).contains("night"));
}
TEST_CASE("the panel is given names in plain letters, as MSFS can't draw every accented one") {
    LabelPanel panel = opened();
    label::Label l = thy();
    l.card.origin = label::airportOf("EFKT");
    l.card.destination = label::airportOf("BIIS");
    l.card.airline = "Aerol\u00edneas Argentinas";
    const auto card = json::parse(*panel.next(l, {}, false, t0))["card"];
    CHECK(card["origin"]["city"] == "Kittila");
    CHECK(card["destination"]["city"] == "Isafjordur");
    CHECK(card["airline"] == "Aerolineas Argentinas");
}

// --- The radar style

TEST_CASE("the panel is sent controllers' boxes, and hides the card") {
    label::Flight flight{"WIF2ZD", "", "", "DH8B"};
    flight.wake = "M";
    const std::vector<label::RadarTag> radar{
        label::radarTagFor(flight, 4.4 * 1852, 884, label::Trend::Descending, {0, 0, 0.2}, true),
        label::radarTagFor({"FAR1", "", "", ""}, 1852, 884, label::Trend::Level, {0.9, 0, 0}, false)};
    LabelPanel panel = opened();
    const json m = json::parse(*panel.next(radar, false, t0));
    CHECK(m["show"] == false);
    CHECK(m["radar"]["width"] == label::radarSize(1440).x);
    REQUIRE(m["radar"]["boxes"].size() == 1);
    const json& b = m["radar"]["boxes"][0];
    const auto at = label::RadarPlacer{}.place(radar, {2560, 1440}, 1.6 * 1440).at(0).value();
    CHECK(b["x"] == at.at.x);
    CHECK(b["y"] == at.at.y);
    CHECK(b["line"] == json{at.from.x - at.at.x, at.from.y - at.at.y, at.to.x - at.at.x, at.to.y - at.at.y});
    CHECK(b["callsign"] == "WIF2ZD");
    CHECK(b["wake"] == "M");
    CHECK(b["altitude"] == "A029");
    CHECK(b["trend"] == -1);
    CHECK(b["aircraft"] == "DH8B");
    CHECK(b["distance"] == "4.4");
    CHECK(b["followed"] == true);
}
TEST_CASE("a picture full of boxes fits in a message") {
    std::vector<label::RadarTag> radar;
    for (int i = 0; i < 100; ++i) {
        label::Flight flight{"ABCDEF12", "", "", "B77W"};
        const std::string callsign = "ABCDEF" + std::to_string(i);
        flight.callsign = callsign;
        flight.wake = "H";
        radar.push_back(label::radarTagFor(flight, 5000, 10'000, label::Trend::Descending,
                                           {-0.4 + 0.09 * (i % 10), 0.25 - 0.055 * (i / 10), 0}, i == 0));
    }
    LabelPanel panel = opened();
    const std::string sent = panel.next(radar, true, t0).value();
    CHECK(json::parse(sent)["radar"]["boxes"].size() == label::kMostTags);
    CHECK(sent.size() < 8192);
}

// --- Opening the panel

TEST_CASE("MSFS is asked to open the panel when there are labels to show, and again until it opens") {
    LabelPanel panel;
    CHECK(panel.askToOpen(true, t0));
    CHECK_FALSE(panel.askToOpen(true, t0 + msfs::kPanelAskEvery - 1ms));
    CHECK(panel.askToOpen(true, t0 + msfs::kPanelAskEvery));
}
TEST_CASE("MSFS isn't asked to open a panel without labels to show") {
    LabelPanel panel;
    CHECK_FALSE(panel.askToOpen(false, t0));
}
TEST_CASE("MSFS isn't asked to open an open panel") {
    LabelPanel panel = opened();
    CHECK_FALSE(panel.askToOpen(true, t0));
}
TEST_CASE("a panel that was asked for is opening for a while") {
    LabelPanel panel;
    panel.askToOpen(true, t0);
    CHECK(panel.opening(t0 + msfs::kPanelOpensWithin - 1ms));
    CHECK_FALSE(panel.opening(t0 + msfs::kPanelOpensWithin));
}
TEST_CASE("an open panel, or one nobody wants, isn't opening") {
    LabelPanel panel;
    CHECK_FALSE(panel.opening(t0));
    panel.askToOpen(true, t0);
    panel.received(kOpen, t0);
    CHECK_FALSE(panel.opening(t0));
}
TEST_CASE("what the toolbar's script says is kept once, and opens nothing") {
    LabelPanel panel;
    CHECK(panel.received(R"({"toolbar":"asked"})", t0));
    CHECK_FALSE(panel.open(t0));
    CHECK(panel.toolbarSaid() == "asked");
    CHECK_FALSE(panel.toolbarSaid().has_value());
}
