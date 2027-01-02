// Turning ChasePlane off while Spyglass has MSFS's camera (ADR 0025).
#include <doctest/doctest.h>

#include "spyglass/app/controller.h"
#include "spyglass/chaseplane/switch.h"

using namespace spyglass;
using namespace std::chrono_literals;
using chaseplane::Clock;
using chaseplane::Switch;
using Messages = std::vector<std::string>;

namespace {

const Clock::time_point kT0{1h};
const std::string kInitialized =
    R"({"message":"initialized","payload":{"chaseplane_version":"2026.39.1.16"}})";
const std::string kOn =
    R"({"message":"camera_runtime_state","status":200,"payload":{"master_enabled":true}})";
const std::string kOff = R"({"message":"cam_mode_set","status":200,"payload":{"master_enabled":false}})";

std::string turn(bool on, int id) {
    return R"({"command":"set_master_enabled","message":"api_request","payload":{"enabled":)" +
           std::string(on ? "true" : "false") + R"(},"request_id":"spyglass-)" + std::to_string(id) + "\"}";
}
std::string reply(int id, int status = 200) {
    return R"({"message":"api_reply","request_id":"spyglass-)" + std::to_string(id) + R"(","status":)" +
           std::to_string(status) + R"(,"error":"no","payload":{}})";
}

// A ChasePlane that runs and is on.
struct Running {
    Switch s;
    Running() { s.step(false, true, {kInitialized, kOn}, kT0); }
};

// One that Spyglass turned off, to take the camera.
struct Taken : Running {
    Taken() {
        s.step(true, true, {}, kT0);
        s.step(true, true, {reply(1), kOff}, kT0 + 100ms);
        s.step(true, true, {}, kT0 + 1500ms);
        REQUIRE(s.ready());
    }
};

}  // namespace

TEST_CASE("without ChasePlane the camera is taken at once") {
    Switch s;
    s.step(false, false, {}, kT0);
    CHECK(s.step(true, false, {}, kT0).send.empty());
    CHECK(s.ready());
}

TEST_CASE("an acquire waits until it is known whether ChasePlane runs, but not for ever") {
    Switch s;
    s.step(true, std::nullopt, {}, kT0);
    CHECK_FALSE(s.ready());
    SUBCASE("it doesn't") { s.step(true, false, {}, kT0 + 2s); }
    SUBCASE("it never says") { s.step(true, true, {}, kT0 + 3s); }
    CHECK(s.ready());
}

TEST_CASE("the longest wait ends before the user is told the sim didn't answer") {
    CHECK(chaseplane::kPatience < app::kConfirmWait);
}

TEST_CASE("ChasePlane is greeted, and left alone until the camera is wanted") {
    Switch s;
    CHECK(s.step(false, true, {}, kT0).send ==
          Messages{R"({"message":"api_connect","payload":{"client_name":"Spyglass"}})"});
    CHECK(s.step(false, true, {kInitialized, kOn, "PING", R"({"message":"airports"})"}, kT0).send.empty());
}

TEST_CASE("ChasePlane is turned off before the camera is taken") {
    Running r;
    CHECK(r.s.step(true, true, {}, kT0).send == Messages{turn(false, 1)});
    CHECK_FALSE(r.s.ready());
    r.s.step(true, true, {reply(1)}, kT0 + 100ms);
    CHECK_FALSE(r.s.ready());
    CHECK(r.s.step(true, true, {}, kT0 + 1500ms).send.empty());
    CHECK(r.s.ready());
}

TEST_CASE("ChasePlane is turned on again once the camera is let go, and when Spyglass closes") {
    Taken t;
    CHECK(t.s.owes());
    SUBCASE("let go") {
        CHECK(t.s.step(false, true, {}, kT0 + 5s).send == Messages{turn(true, 2)});
        CHECK(t.s.finish().empty());
        CHECK_FALSE(t.s.owes());
    }
    SUBCASE("closed") { CHECK(t.s.finish() == Messages{turn(true, 2)}); }
}

TEST_CASE("a ChasePlane the user turned off stays off") {
    Switch s;
    s.step(false, true, {kInitialized, kOff}, kT0);
    CHECK(s.step(true, true, {}, kT0).send.empty());
    CHECK(s.ready());
    CHECK(s.step(false, true, {}, kT0 + 5s).send.empty());
}

TEST_CASE("a ChasePlane the user turns on again isn't turned off a second time") {
    Taken t;
    CHECK(t.s.step(true, true, {kOn}, kT0 + 5s).send.empty());
    CHECK(t.s.step(false, true, {}, kT0 + 6s).send.empty());
}

TEST_CASE("the camera is taken anyway when ChasePlane doesn't turn off") {
    Running r;
    r.s.step(true, true, {}, kT0);
    Switch::Step got;
    SUBCASE("it says nothing") { got = r.s.step(true, true, {kOn}, kT0 + 3s); }
    SUBCASE("it refuses") { got = r.s.step(true, true, {reply(1, 500)}, kT0 + 1s); }
    CHECK(r.s.ready());
    CHECK(got.errors.size() == 1);
    CHECK(got.lines.size() == 1);
}

TEST_CASE("a ChasePlane that starts while Spyglass has the camera is turned off, without letting go") {
    Switch s;
    s.step(true, false, {}, kT0);
    s.step(true, true, {}, kT0 + 60s);
    CHECK(s.step(true, true, {kInitialized, kOn}, kT0 + 61s).send == Messages{turn(false, 1)});
    CHECK(s.ready());
}

TEST_CASE("a ChasePlane that was away when the camera was let go is turned on when it is back") {
    Taken t;
    t.s.step(true, false, {}, kT0 + 5s);
    CHECK(t.s.step(false, false, {}, kT0 + 6s).send.empty());
    t.s.step(false, true, {}, kT0 + 9s);
    CHECK(t.s.step(false, true, {kInitialized, kOff}, kT0 + 10s).send == Messages{turn(true, 2)});
}
