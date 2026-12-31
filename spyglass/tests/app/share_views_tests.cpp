// Sharing views: an import never changes the user's own, and an export holds only views.
#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <random>

#include "../support/app_fixtures.h"
#include "spyglass/app/share_views.h"

using namespace spyglass;
using namespace spyglass::testing;
using app::Controller;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    TempDir() : path(fs::temp_directory_path() / ("spyglass-app-" + std::to_string(std::random_device{}()))) {
        fs::create_directories(path);
    }
    ~TempDir() { fs::remove_all(path); }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

protocol::View viewAt(double altM) { return {altM, 90, 51.47, -0.46, -3, 2}; }

using Named = std::vector<std::pair<const char*, protocol::View>>;

protocol::AirportViews at(const char* icao, const Named& views,
                          std::optional<std::string> marked = std::nullopt) {
    protocol::AirportViews out{std::move(marked), icao, {}};
    for (const auto& [name, view] : views) out.views.push_back({name, view});
    return out;
}

protocol::SavedViews saved(std::vector<protocol::AirportViews> airports) {
    return {std::move(airports), std::nullopt, std::nullopt, std::nullopt, std::nullopt};
}

Controller with(const protocol::SavedViews& views) {
    Controller c = connected();
    c.load(views);
    return c;
}

Lines list(Controller& c, const char* icao) {
    return c.command(console::ListViews{session::Icao::parse(icao)}, kT0);
}

bool says(const Lines& lines, const std::string& line) {
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

}  // namespace

TEST_CASE("imported views are listed, and kept for the next run") {
    Controller c = connected();
    const auto lines = c.importViews(saved({at("EGLL", {{"tower", viewAt(100)}, {"north", viewAt(20)}})}));
    CHECK(lines ==
          Lines{"imported 2 views:", "EGLL: tower, north", "position load <ICAO> <view> goes to one"});
    CHECK(c.viewsToSave()->airports.at(0).views.size() == 2);
}

TEST_CASE("an import changes no view already saved") {
    Controller c = with(saved({at("EGLL", {{"tower", viewAt(100)}})}));
    const auto lines =
        c.importViews(saved({at("EGLL", {{"tower", viewAt(50)}, {"north", viewAt(20)}}, "north")}));
    CHECK(says(lines, "EGLL: tower-2, north"));
    CHECK(says(lines, "1 view got a number, as you have others with those names"));
    CHECK(list(c, "EGLL") == Lines{"EGLL: tower (default), tower-2, north"});
    CHECK(c.viewsToSave()->airports.at(0).views.at(0).view.altM == 100);
}

TEST_CASE("importing the same file again adds nothing") {
    Controller c = with(saved({at("EGLL", {{"tower", viewAt(100)}})}));
    const auto file = saved({at("EGLL", {{"tower", viewAt(50)}, {"north", viewAt(20)}})});
    c.importViews(file);
    c.viewsSaved();
    CHECK(c.importViews(file) == Lines{"2 views you already had"});
    CHECK_FALSE(c.viewsToSave().has_value());
}

TEST_CASE("a new airport keeps the default its views came with") {
    Controller c = connected();
    c.importViews(saved({at("EGLL", {{"tower", viewAt(100)}, {"north", viewAt(20)}}, "north")}));
    CHECK(list(c, "EGLL") == Lines{"EGLL: tower, north (default)"});
}

TEST_CASE("a long name is cut short for its number") {
    const char* name = "a-name-of-thirty-two-characters0";
    Controller c = with(saved({at("EGLL", {{name, viewAt(100)}})}));
    CHECK(says(c.importViews(saved({at("EGLL", {{name, viewAt(50)}})})),
               "EGLL: a-name-of-thirty-two-character-2"));
}

TEST_CASE("a view no camera can be at is left out") {
    Controller c = connected();
    protocol::View zoomed = viewAt(10);
    zoomed.zoom = 1e300;
    const auto lines = c.importViews(
        saved({at("EGLL", {{"space", viewAt(1e300)}, {"zoomed", zoomed}, {"ok", viewAt(10)}})}));
    CHECK(says(lines, "2 views left out: not a place a camera can be"));
    CHECK(list(c, "EGLL") == Lines{"EGLL: ok (default)"});
}

TEST_CASE("views past an airport's limit are left out") {
    Controller c = connected();
    auto many = at("EGLL", {});
    for (int i = 0; i < 100; ++i) many.views.push_back({"v" + std::to_string(i), viewAt(i)});
    c.importViews(saved({many}));
    CHECK(c.importViews(saved({at("EGLL", {{"extra", viewAt(500)}})})) ==
          Lines{"1 view left out: at most 500 airports, and 100 views at each"});
}

TEST_CASE("an import of many airports names the first ten") {
    protocol::SavedViews many = saved({});
    for (char x = 'A'; x <= 'L'; ++x)
        many.airports.push_back(at((std::string("EGK") + x).c_str(), {{"tower", viewAt(1)}}));
    const auto lines = connected().importViews(many);
    CHECK(lines.size() == 13);
    CHECK(says(lines, "and 2 more"));
}

TEST_CASE("an import at one airport makes it the one in context") {
    Controller c = connected();
    c.importViews(saved({at("EGCC", {{"tower", viewAt(1)}})}));
    CHECK(c.command(console::ListViews{}, kT0) == Lines{"EGCC: tower (default)"});
}

TEST_CASE("an export imports on another Spyglass") {
    TempDir dir;
    Controller from =
        with(saved({at("EGLL", {{"tower", viewAt(100.123456789)}}), at("EGCC", {{"park", viewAt(9)}})}));
    const auto lines = app::carryOut(from, console::ExportViews{session::Icao::parse("EGLL")}, kT0, dir.path);
    CHECK(lines.at(0).starts_with("exported 1 view to "));
    REQUIRE(fs::exists(dir.path / "spyglass-views-EGLL.zip"));
    Controller to = connected();
    const auto path = (dir.path / "spyglass-views-EGLL.zip").string();
    CHECK(says(app::carryOut(to, console::ImportViews{path}, kT0, dir.path), "EGLL: tower"));
    CHECK(to.viewsToSave()->airports.at(0).views.at(0).view.altM == 100.123456789);
    // Nothing is lost on the way, so it is still the same view to the one who shared it.
    CHECK(app::importViews(from, path) == Lines{"1 view you already had"});
}

TEST_CASE("an export never replaces a file") {
    TempDir dir;
    Controller c = with(saved({at("EGLL", {{"tower", viewAt(100)}})}));
    app::exportViews(c, {std::nullopt, true}, dir.path);
    app::exportViews(c, {std::nullopt, true}, dir.path);
    CHECK(fs::exists(dir.path / "spyglass-views-all.zip"));
    CHECK(fs::exists(dir.path / "spyglass-views-all-2.zip"));
}

TEST_CASE("an export with nothing to share says why") {
    TempDir dir;
    Controller c = connected();
    CHECK(app::exportViews(c, {session::Icao::parse("EGLL"), false}, dir.path) ==
          Lines{"no views saved at EGLL"});
    CHECK(app::exportViews(c, {std::nullopt, true}, dir.path).at(0).starts_with("no views saved to export"));
    CHECK(app::exportViews(c, {std::nullopt, false}, dir.path).at(0).starts_with("no airport in context"));
    CHECK(fs::is_empty(dir.path));
}

TEST_CASE("an export that can't be written says so") {
    Controller c = with(saved({at("EGLL", {{"tower", viewAt(100)}})}));
    CHECK(app::exportViews(c, {std::nullopt, true}, "/nowhere/at/all").at(0).starts_with("[SHARE-WRITE]"));
}
