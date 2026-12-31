// A Spyglass that EuroScope started closes once every EuroScope has (ADR 0013 rule 9).
#include <doctest/doctest.h>

#include <set>
#include <vector>

#include "spyglass/app/euroscope_watch.h"

using namespace spyglass;

namespace {

// Processes that end when told to.
struct Processes {
    std::set<std::uint32_t> ended;
    std::vector<std::uint32_t> opened;

    app::EuroScopeWatch::Open open() {
        return [this](std::uint32_t id) {
            opened.push_back(id);
            return [this, id] { return ended.contains(id); };
        };
    }
};

}  // namespace

TEST_CASE("Spyglass closes with the EuroScope that started it") {
    Processes processes;
    const app::EuroScopeWatch watch(10, processes.open());
    CHECK_FALSE(watch.allClosed());
    processes.ended.insert(10);
    CHECK(watch.allClosed());
}

TEST_CASE("Spyglass stays until the last EuroScope closes, whichever started it") {
    Processes processes;
    app::EuroScopeWatch watch(10, processes.open());
    watch.heard(10);
    watch.heard(20);
    processes.ended.insert(10);
    CHECK_FALSE(watch.allClosed());
    processes.ended.insert(20);
    CHECK(watch.allClosed());
}

TEST_CASE("a second EuroScope closing first leaves Spyglass open") {
    Processes processes;
    app::EuroScopeWatch watch(10, processes.open());
    watch.heard(20);
    processes.ended.insert(20);
    CHECK_FALSE(watch.allClosed());
}

TEST_CASE("each EuroScope is opened once, however often it is heard") {
    Processes processes;
    app::EuroScopeWatch watch(10, processes.open());
    for (int i = 0; i < 3; ++i) {
        watch.heard(10);
        watch.heard(20);
    }
    CHECK(processes.opened == std::vector<std::uint32_t>{10, 20});
}

TEST_CASE("a Spyglass the user started stays open when EuroScope closes") {
    Processes processes;
    app::EuroScopeWatch watch(std::nullopt, processes.open());
    CHECK_FALSE(watch.allClosed());
    watch.heard(10);
    processes.ended.insert(10);
    CHECK_FALSE(watch.allClosed());
    CHECK(processes.opened.empty());
}
