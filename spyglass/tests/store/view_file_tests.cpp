// The saved views between runs: a missing file is a first run, a bad one is reported, never fatal.
#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <random>

#include "spyglass/store/view_file.h"

using namespace spyglass;
namespace fs = std::filesystem;

namespace {

const protocol::View kTowerView{106.1, 269, 51.154355, -0.183988, -5, 2};
protocol::SavedViews savedAt(const protocol::View& view) {
    return {{protocol::AirportViews{std::nullopt, "EGKK", {{"tower", view}}}},
            std::nullopt,
            std::nullopt,
            std::nullopt,
            std::nullopt};
}
const protocol::SavedViews kSaved = savedAt(kTowerView);

double firstLatDeg(const store::Loaded& loaded) {
    return std::get<protocol::SavedViews>(loaded).airports.at(0).views.at(0).view.latDeg;
}

// A fresh directory for one test, removed after it.
struct TempDir {
    fs::path path;
    TempDir()
        : path(fs::temp_directory_path() / ("spyglass-store-" + std::to_string(std::random_device{}()))) {
        fs::create_directories(path);
    }
    ~TempDir() { fs::remove_all(path); }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

void write(const fs::path& path, const char* text) { std::ofstream(path) << text; }

}  // namespace

TEST_CASE("no file is no saved views") {
    TempDir dir;
    CHECK(std::holds_alternative<store::NoSavedView>(store::ViewFile(dir.path / "view.json").load()));
}

TEST_CASE("saved views load back") {
    TempDir dir;
    const store::ViewFile file(dir.path / "view.json");
    REQUIRE_FALSE(file.save(kSaved).has_value());
    CHECK(firstLatDeg(file.load()) == doctest::Approx(51.154355));
}

TEST_CASE("the settings load back, with no views too") {
    TempDir dir;
    const store::ViewFile file(dir.path / "view.json");
    REQUIRE_FALSE(file.save({{}, false, 60, 10, 8}).has_value());
    CHECK(std::get<protocol::SavedViews>(file.load()).cinematic == false);
    CHECK(std::get<protocol::SavedViews>(file.load()).panDegPerSecond == 60);
    CHECK(std::get<protocol::SavedViews>(file.load()).rangeNm == 10);
    CHECK(std::get<protocol::SavedViews>(file.load()).voiceStaySeconds == 8);
}

TEST_CASE("saving replaces the views saved before") {
    TempDir dir;
    const store::ViewFile file(dir.path / "view.json");
    file.save(kSaved);
    protocol::View moved = kTowerView;
    moved.latDeg = 53.361379;
    file.save(savedAt(moved));
    CHECK(firstLatDeg(file.load()) == doctest::Approx(53.361379));
}

TEST_CASE("saving creates the folder") {
    TempDir dir;
    const store::ViewFile file(dir.path / "Spyglass" / "view.json");
    file.save(kSaved);
    CHECK(std::holds_alternative<protocol::SavedViews>(file.load()));
}

TEST_CASE("a file that isn't a view is an error, with the reason") {
    TempDir dir;
    write(dir.path / "view.json", "not json");
    const auto loaded = store::ViewFile(dir.path / "view.json").load();
    CHECK(std::get<store::StoreError>(loaded).detail.starts_with("[LINK-JSON]"));
}

TEST_CASE("a view the schema refuses is an error") {
    TempDir dir;
    write(dir.path / "view.json", R"({"latDeg":51})");
    const auto loaded = store::ViewFile(dir.path / "view.json").load();
    CHECK(std::get<store::StoreError>(loaded).detail.starts_with("[LINK-SCHEMA]"));
}

TEST_CASE("a view that can't be written is an error") {
    TempDir dir;
    write(dir.path / "blocker", "a file where the folder should be");
    const auto error = store::ViewFile(dir.path / "blocker" / "view.json").save(kSaved);
    CHECK(error->detail.starts_with("[STORE-DIR]"));
}

TEST_CASE("a leftover from an interrupted save is overwritten") {
    TempDir dir;
    write(dir.path / "view.json.new", "half a view from a crash, longer than a whole one would be ......");
    const store::ViewFile file(dir.path / "view.json");
    file.save(kSaved);
    CHECK(std::holds_alternative<protocol::SavedViews>(file.load()));
}

TEST_CASE("the most views the app keeps load back") {
    TempDir dir;
    protocol::SavedViews most;
    for (int a = 0; a < 500; ++a) {
        const auto letter = [a](int by) { return static_cast<char>('A' + a / by % 26); };
        protocol::AirportViews airport{std::nullopt, {'E', letter(676), letter(26), letter(1)}, {}};
        for (int v = 0; v < 100; ++v)
            airport.views.push_back({"a-name-of-thirty-two-characters" + std::to_string(v % 10), kTowerView});
        most.airports.push_back(std::move(airport));
    }
    const store::ViewFile file(dir.path / "view.json");
    REQUIRE_FALSE(file.save(most).has_value());
    CHECK(std::get<protocol::SavedViews>(file.load()).airports.size() == 500);
}
