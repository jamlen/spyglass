// How a label moves between the places it is given.
#include <doctest/doctest.h>

#include <cstdlib>

#include "spyglass/label/glide.h"

using namespace spyglass;
using namespace std::chrono_literals;
using label::Pixels;

namespace {
const label::Glide::Clock::time_point kT0 = label::Glide::Clock::time_point{} + 1h;
}  // namespace

TEST_CASE("a label glides evenly to its place and stays there") {
    label::Glide g;
    g.jump({100, 50});
    CHECK(g.at(kT0) == Pixels{100, 50});
    g.go({200, 0}, kT0, 50ms);
    CHECK(g.at(kT0) == Pixels{100, 50});
    CHECK(g.at(kT0 + 25ms) == Pixels{150, 25});
    CHECK(g.at(kT0 + 50ms) == Pixels{200, 0});
    CHECK(g.at(kT0 + 1s) == Pixels{200, 0});
}
TEST_CASE("a new place on the way is gone to from where the label is") {
    label::Glide g;
    g.jump({0, 0});
    g.go({100, 0}, kT0, 50ms);
    g.go({0, 0}, kT0 + 25ms, 50ms);
    CHECK(g.at(kT0 + 25ms) == Pixels{50, 0});
    CHECK(g.at(kT0 + 50ms) == Pixels{25, 0});
}
TEST_CASE("the same place again doesn't slow the label down") {
    label::Glide g;
    g.jump({0, 0});
    g.go({100, 0}, kT0, 50ms);
    g.go({100, 0}, kT0 + 25ms, 50ms);
    CHECK(g.at(kT0 + 50ms) == Pixels{100, 0});
}
TEST_CASE("a label keeps moving in even steps while the camera pans and the reports come unevenly") {
    label::Glide g;
    label::Pace pace;
    g.jump({0, 0});
    // 1000 pixels a second, reported every 50 or 67 ms; looked at every 5 ms once it is under way.
    auto reportAt = kT0;
    int reports = 0, last = 0;
    for (auto now = kT0; now < kT0 + 2s; now += 5ms) {
        if (now >= reportAt) {
            const auto x = std::chrono::duration<double>(now - kT0).count() * 1000;
            g.go({static_cast<int>(x), 0}, now, pace.heard(now));
            reportAt = now + (++reports % 2 == 0 ? 50ms : 67ms);
        }
        const int x = g.at(now).x;
        if (now > kT0 + 500ms) {
            CHECK(x - last >= 3);
            CHECK(x - last <= 8);
        }
        last = x;
    }
}
