// The camera loop's longest gap, which the window shows and the log keeps (ADR 0021).
#include <doctest/doctest.h>

#include "spyglass/app/loop_gaps.h"

using namespace spyglass;
using namespace std::chrono_literals;

namespace {

constexpr app::LoopGaps::Clock::time_point kStart{};

}  // namespace

TEST_CASE("a loop that hasn't gone round twice has no gap") {
    app::LoopGaps gaps;
    gaps.round(kStart + 5s);
    CHECK(gaps.take() == 0ms);
}

TEST_CASE("the longest gap between rounds is given") {
    app::LoopGaps gaps;
    for (const auto at : {0ms, 2ms, 18ms, 20ms}) gaps.round(kStart + at);
    CHECK(gaps.take() == 16ms);
}

TEST_CASE("each answer covers the time since the last one") {
    app::LoopGaps gaps;
    for (const auto at : {0ms, 16ms}) gaps.round(kStart + at);
    gaps.take();
    CHECK(gaps.take() == 0ms);
    gaps.round(kStart + 19ms);
    CHECK(gaps.take() == 3ms);
}
