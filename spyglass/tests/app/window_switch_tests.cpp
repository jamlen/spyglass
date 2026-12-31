// What turns Spyglass's window on and off, between the camera's loop and the main thread (ADR 0021 rule 9).
#include <doctest/doctest.h>

#include <thread>

#include "spyglass/app/window_switch.h"

using spyglass::app::WindowSwitch;

TEST_CASE("the window opens when it is turned on, and the main thread waits for that") {
    WindowSwitch s;
    CHECK(s.want(false));
    CHECK_FALSE(s.want(false));
    std::thread loop([&] { s.want(true); });
    CHECK(s.wait());
    loop.join();
    CHECK(s.wanted());
    CHECK_FALSE(s.atStart());
    s.want(false);
    CHECK_FALSE(s.wanted());
}

TEST_CASE("a window wanted from the start is known as such") {
    WindowSwitch s;
    s.want(true);
    CHECK(s.atStart());
    s.want(false);
    s.want(true);
    CHECK_FALSE(s.atStart());
}

TEST_CASE("no window is wanted once the loop has ended") {
    WindowSwitch s;
    s.want(true);
    s.finish();
    CHECK_FALSE(s.wanted());
    CHECK_FALSE(s.wait());
}

TEST_CASE("a window that failed stays closed until it is turned on again") {
    WindowSwitch s;
    s.want(true);
    s.failed("no WebView2");
    s.want(true);
    CHECK_FALSE(s.wanted());
    CHECK(s.failure() == "no WebView2");
    CHECK_FALSE(s.failure());
    s.want(false);
    s.want(true);
    CHECK(s.wanted());
}
