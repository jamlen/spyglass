// Key presses as counts (issue #31, ADR 0012 rules 1 and 3).
#include <doctest/doctest.h>

#include "spyglass/sim/keys.h"

using namespace spyglass;
using namespace std::chrono_literals;
using sim::Key;
using sim::KeyCounter;

namespace {

const std::chrono::steady_clock::time_point kT0 = std::chrono::steady_clock::time_point{} + 1h;

// `key` held from kT0 for `held`, reported every 10 ms as a sim's frames would.
KeyCounter heldFor(Key key, std::chrono::milliseconds held) {
    KeyCounter keys;
    for (auto t = 0ms; t <= held; t += 10ms) keys.down(key, kT0 + t);
    keys.up(key);
    return keys;
}

}  // namespace

TEST_CASE("a press counts once") { CHECK(heldFor(Key::LookLeft, 0ms).counts().lookLeft == 1); }

TEST_CASE("a key held for less than the repeat counts once") {
    CHECK(heldFor(Key::LookLeft, sim::kKeyRepeat - 10ms).counts().lookLeft == 1);
}

TEST_CASE("a key held for the repeat counts again") {
    CHECK(heldFor(Key::LookLeft, sim::kKeyRepeat).counts().lookLeft == 2);
}

TEST_CASE("a key held for three and a half repeats counts four times") {
    CHECK(heldFor(Key::ZoomIn, 3 * sim::kKeyRepeat + sim::kKeyRepeat / 2).counts().zoomIn == 4);
}

TEST_CASE("a key let go and pressed again counts at once") {
    KeyCounter keys;
    keys.down(Key::LookUp, kT0);
    keys.up(Key::LookUp);
    keys.down(Key::LookUp, kT0 + 10ms);
    CHECK(keys.counts().lookUp == 2);
}

TEST_CASE("each key counts into its own count") {
    KeyCounter keys;
    keys.down(Key::LookLeft, kT0);
    keys.down(Key::LookRight, kT0);
    keys.down(Key::LookRight, kT0 + 1ms);
    keys.down(Key::LookUp, kT0);
    keys.down(Key::LookDown, kT0);
    keys.down(Key::ZoomIn, kT0);
    keys.down(Key::ZoomOut, kT0);
    const protocol::Keys c = keys.counts();
    CHECK((c.lookLeft == 1 && c.lookRight == 1 && c.lookUp == 1 && c.lookDown == 1 && c.zoomIn == 1 &&
           c.zoomOut == 1));
}
