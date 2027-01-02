// Named views per airport (issue #44).
#include <doctest/doctest.h>

#include "spyglass/session/saved_views.h"

using namespace spyglass::session;
using spyglass::rig::GeoPoint;

namespace {

Icao icao(const char* raw) { return *Icao::parse(raw); }
ViewName name(const char* raw) { return *ViewName::parse(raw); }

// EGCC's tower cab, and a point 2 km east of it.
const GeoPoint kEgccTower{53.361379, -2.271891, 124.9};
const View kTower = *View::make(kEgccTower, {240, -3}, 2);
const View kPark = *View::make({53.361379, -2.241891, 80}, {270, 0}, 1);
// EDDF, far from EGCC.
const View kApron = *View::make({50.0379, 8.5622, 130}, {90, -2}, 1.5);

}  // namespace

TEST_CASE("an ICAO is upper-cased") { CHECK(icao("egcc").value() == "EGCC"); }

TEST_CASE("an ICAO must be four letters") { CHECK_FALSE(Icao::parse("EGC").has_value()); }

TEST_CASE("an ICAO can't have digits") { CHECK_FALSE(Icao::parse("EG1C").has_value()); }

TEST_CASE("a view name is lower-cased") { CHECK(name("Viewing-Park").value() == "viewing-park"); }

TEST_CASE("a view name takes digits, hyphens and underscores") {
    CHECK(name("rwy_23r-2").value() == "rwy_23r-2");
}

TEST_CASE("a view name can't have a dot") { CHECK_FALSE(ViewName::parse("tower.1").has_value()); }

TEST_CASE("a view name can't be empty") { CHECK_FALSE(ViewName::parse("").has_value()); }

TEST_CASE("a view name can't be longer than 32 characters") {
    CHECK_FALSE(ViewName::parse(std::string(33, 'a')).has_value());
}

TEST_CASE("a saved view is found by its airport and name") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    CHECK(saved.find(icao("EGCC"), name("tower"))->camera().altM == 124.9);
}

TEST_CASE("a view isn't found at another airport") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    CHECK_FALSE(saved.find(icao("EDDF"), name("tower")).has_value());
}

TEST_CASE("saving a new name adds it") {
    SavedViews saved;
    CHECK(saved.save(icao("EGCC"), name("tower"), kTower) == SaveResult::Added);
}

TEST_CASE("saving a name used before replaces its view") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("tower"), kPark);
    CHECK(saved.find(icao("EGCC"), name("tower"))->camera().altM == 80);
}

TEST_CASE("saving a name used before says it replaced it") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    CHECK(saved.save(icao("EGCC"), name("tower"), kPark) == SaveResult::Replaced);
}

TEST_CASE("a full airport takes no new name") {
    SavedViews saved;
    for (std::size_t i = 0; i < kMaxViewsPerAirport; ++i)
        saved.save(icao("EGCC"), name(("v" + std::to_string(i)).c_str()), kTower);
    CHECK(saved.save(icao("EGCC"), name("one-more"), kTower) == SaveResult::Full);
}

TEST_CASE("a full airport still replaces a name it has") {
    SavedViews saved;
    for (std::size_t i = 0; i < kMaxViewsPerAirport; ++i)
        saved.save(icao("EGCC"), name(("v" + std::to_string(i)).c_str()), kTower);
    CHECK(saved.save(icao("EGCC"), name("v0"), kPark) == SaveResult::Replaced);
}

TEST_CASE("the first view saved at an airport is its default") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("park"), kPark);
    CHECK(saved.defaultView(icao("EGCC")) == name("tower"));
}

TEST_CASE("a view marked as default is the default") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("park"), kPark);
    saved.markDefault(icao("EGCC"), name("park"));
    CHECK(saved.defaultView(icao("EGCC")) == name("park"));
}

TEST_CASE("a name that isn't saved can't be marked as default") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    CHECK_FALSE(saved.markDefault(icao("EGCC"), name("park")));
}

TEST_CASE("an airport with no views has no default") {
    CHECK_FALSE(SavedViews().defaultView(icao("EGCC")).has_value());
}

TEST_CASE("a removed view is gone") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("park"), kPark);
    saved.remove(icao("EGCC"), name("tower"));
    CHECK_FALSE(saved.find(icao("EGCC"), name("tower")).has_value());
}

TEST_CASE("removing the marked default leaves the first view as the default") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("park"), kPark);
    saved.save(icao("EGCC"), name("apron"), kPark);
    saved.markDefault(icao("EGCC"), name("apron"));
    saved.remove(icao("EGCC"), name("apron"));
    CHECK(saved.defaultView(icao("EGCC")) == name("tower"));
}

TEST_CASE("removing a name that isn't saved says so") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    CHECK_FALSE(saved.remove(icao("EGCC"), name("park")));
}

TEST_CASE("a renamed view keeps its place, its camera and its mark as default") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("park"), kPark);
    saved.markDefault(icao("EGCC"), name("tower"));
    CHECK(saved.rename(icao("EGCC"), name("tower"), name("cab")) == RenameResult::Renamed);
    const AirportViews& at = *saved.at(icao("EGCC"));
    REQUIRE(at.views.size() == 2);
    CHECK(at.views[0].name == name("cab"));
    CHECK(at.views[0].view.zoom() == kTower.zoom());
    CHECK(at.marked == name("cab"));
}

TEST_CASE("renaming another view leaves the default as it was") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("park"), kPark);
    saved.markDefault(icao("EGCC"), name("park"));
    saved.rename(icao("EGCC"), name("tower"), name("cab"));
    CHECK(saved.defaultView(icao("EGCC")) == name("park"));
}

TEST_CASE("a view can't be renamed to another view's name") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCC"), name("park"), kPark);
    CHECK(saved.rename(icao("EGCC"), name("tower"), name("park")) == RenameResult::Taken);
    CHECK(saved.find(icao("EGCC"), name("tower")).has_value());
    CHECK(saved.find(icao("EGCC"), name("park"))->zoom() == kPark.zoom());
}

TEST_CASE("renaming a view that isn't saved says so") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    CHECK(saved.rename(icao("EGCC"), name("park"), name("cab")) == RenameResult::Missing);
    CHECK(saved.rename(icao("EDDF"), name("tower"), name("cab")) == RenameResult::Missing);
}

TEST_CASE("an airport whose last view is removed is gone") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.remove(icao("EGCC"), name("tower"));
    CHECK(saved.airports().empty());
}

TEST_CASE("the airport with a view within 8 km is nearby") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("park"), kPark);
    saved.save(icao("EDDF"), name("apron"), kApron);
    CHECK(saved.nearby(kEgccTower) == icao("EGCC"));
}

TEST_CASE("no airport is nearby when none has a view within 8 km") {
    SavedViews saved;
    saved.save(icao("EDDF"), name("apron"), kApron);
    CHECK_FALSE(saved.nearby(kEgccTower).has_value());
}

TEST_CASE("no airport is nearby when two have views within 8 km") {
    SavedViews saved;
    saved.save(icao("EGCC"), name("tower"), kTower);
    saved.save(icao("EGCB"), name("park"), kPark);
    CHECK_FALSE(saved.nearby(kEgccTower).has_value());
}

TEST_CASE("reading an airport twice keeps the first") {
    const SavedViews saved({{icao("EGCC"), {{name("tower"), kTower}}, std::nullopt},
                            {icao("EGCC"), {{name("park"), kPark}}, std::nullopt}});
    CHECK_FALSE(saved.find(icao("EGCC"), name("park")).has_value());
}

TEST_CASE("reading a name twice at one airport keeps the first") {
    const SavedViews saved({{icao("EGCC"), {{name("tower"), kTower}, {name("tower"), kPark}}, std::nullopt}});
    CHECK(saved.find(icao("EGCC"), name("tower"))->camera().altM == 124.9);
}

TEST_CASE("reading a mark that names no view drops it") {
    const SavedViews saved({{icao("EGCC"), {{name("tower"), kTower}}, name("park")}});
    CHECK_FALSE(saved.at(icao("EGCC"))->marked.has_value());
}

TEST_CASE("reading an airport with no views drops it") {
    const SavedViews saved({{icao("EGCC"), {}, std::nullopt}});
    CHECK(saved.airports().empty());
}
