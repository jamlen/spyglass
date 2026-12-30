#include <doctest/doctest.h>

#include <limits>

#include "spyglass/session/session.h"

using namespace spyglass::session;
using spyglass::rig::Aim;
using spyglass::rig::Callsign;
using spyglass::rig::GeoPoint;
using namespace std::chrono_literals;

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

const GeoPoint kHomeCamera{51.154355, -0.183988, 106.1};
const Aim kHomeAim{269, -5};
const View kHome = *View::make(kHomeCamera, kHomeAim, 2.5);

Callsign cs(const char* raw) { return *Callsign::parse(raw); }

Session session() { return Session(kHome, Range::standard()); }

// 5 NM is 9260 m.
constexpr double kInRangeM = 9000;
constexpr double kOutOfRangeM = 10000;

const ownership::Clock::time_point kT0 = ownership::Clock::time_point{} + 1h;

// Two readings beyond the range, further away the second time: the target is moving away.
void dropForRange(Session& s, const Callsign& callsign) {
    s.targetRange(callsign, kOutOfRangeM, kT0);
    s.targetRange(callsign, kOutOfRangeM + 1000, kT0 + kRangeTrendWindow);
}

// The selected target's callsign, for checks that only care about which aircraft it is.
std::optional<Callsign> selectedCallsign(const Session& s) {
    if (!s.selection() || !s.selection()->target) return std::nullopt;
    return s.selection()->target->callsign;
}

bool selectedOutOfRange(const Session& s) {
    return s.selection() && s.selection()->target && s.selection()->target->outOfRange;
}

}  // namespace

// --- The home view

TEST_CASE("a session with no view yet has no intent") {
    CHECK_FALSE(Session(Range::standard()).intent().has_value());
}

TEST_CASE("a session with no view yet still follows its selection") {
    Session s(Range::standard());
    s.select(Source::Console, cs("EZY41PR"));
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("moving the camera gives the session its view") {
    Session s(Range::standard());
    s.moveTo(kHome);
    CHECK(s.intent()->camera.latDeg == doctest::Approx(51.154355));
}

TEST_CASE("moving the camera replaces the view") {
    Session s = session();
    s.moveTo(*View::make({53.361379, -2.271891, 132.6}, kHomeAim, 1));
    CHECK(s.view()->camera().latDeg == doctest::Approx(53.361379));
}

TEST_CASE("forgetting the view leaves no intent") {
    Session s = session();
    s.forgetView();
    CHECK_FALSE(s.intent().has_value());
}

TEST_CASE("forgetting the view keeps the selection") {
    Session s = session();
    s.select(Source::Console, cs("EZY41PR"));
    s.forgetView();
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("a target dropped for range is not followed") {
    Session s = session();
    s.select(Source::Console, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("the camera is at the home view's latitude") {
    CHECK(session().intent()->camera.latDeg == doctest::Approx(51.154355));
}

TEST_CASE("the camera is at the home view's longitude") {
    CHECK(session().intent()->camera.lonDeg == doctest::Approx(-0.183988));
}

TEST_CASE("the camera is at the home view's altitude") {
    CHECK(session().intent()->camera.altM == doctest::Approx(106.1));
}

TEST_CASE("the resting heading is the home view's") {
    CHECK(session().intent()->restingAim.headingDeg == doctest::Approx(269));
}

TEST_CASE("the resting pitch is the home view's") {
    CHECK(session().intent()->restingAim.pitchDeg == doctest::Approx(-5));
}

TEST_CASE("the zoom is the home view's") { CHECK(session().intent()->zoom == doctest::Approx(2.5)); }

TEST_CASE("a view with a latitude that isn't a number is rejected") {
    CHECK_FALSE(View::make({kNaN, 0, 0}, kHomeAim, 1).has_value());
}

TEST_CASE("a view with an infinite altitude is rejected") {
    CHECK_FALSE(View::make({0, 0, std::numeric_limits<double>::infinity()}, kHomeAim, 1).has_value());
}

TEST_CASE("a view with a latitude beyond 90 is rejected") {
    CHECK_FALSE(View::make({90.1, 0, 0}, kHomeAim, 1).has_value());
}

TEST_CASE("a view with a longitude beyond 180 is rejected") {
    CHECK_FALSE(View::make({0, -180.1, 0}, kHomeAim, 1).has_value());
}

TEST_CASE("a view with a heading of 360 is rejected") {
    CHECK_FALSE(View::make(kHomeCamera, {360, 0}, 1).has_value());
}

TEST_CASE("a view with a negative heading is rejected") {
    CHECK_FALSE(View::make(kHomeCamera, {-1, 0}, 1).has_value());
}

TEST_CASE("a view with a pitch beyond 90 is rejected") {
    CHECK_FALSE(View::make(kHomeCamera, {0, 90.1}, 1).has_value());
}

TEST_CASE("a view with a heading that isn't a number is rejected") {
    CHECK_FALSE(View::make(kHomeCamera, {kNaN, 0}, 1).has_value());
}

TEST_CASE("a view with zoom 0 is rejected") { CHECK_FALSE(View::make(kHomeCamera, kHomeAim, 0).has_value()); }

TEST_CASE("a view with a zoom that isn't a number is rejected") {
    CHECK_FALSE(View::make(kHomeCamera, kHomeAim, kNaN).has_value());
}

TEST_CASE("a view with an infinite zoom is rejected") {
    CHECK_FALSE(View::make(kHomeCamera, kHomeAim, std::numeric_limits<double>::infinity()).has_value());
}

TEST_CASE("a view at the limits is allowed") {
    CHECK(View::make({-90, 180, -400}, {0, -90}, 0.01).has_value());
}

// --- Selecting

TEST_CASE("before any selection there is no target") { CHECK_FALSE(session().intent()->target.has_value()); }

TEST_CASE("before any selection there is no selection") { CHECK_FALSE(session().selection().has_value()); }

TEST_CASE("a selection becomes the target") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("the selection records which source made it") {
    Session s = session();
    s.select(Source::Browser, cs("EZY41PR"));
    CHECK(s.selection()->source == Source::Browser);
}

TEST_CASE("the latest change from any source wins") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.select(Source::Browser, cs("BAW31A"));
    CHECK(s.intent()->target == cs("BAW31A"));
}

TEST_CASE("a source repeating its selection does not take the target back") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.select(Source::Browser, cs("BAW31A"));
    s.select(Source::EuroScope, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("BAW31A"));
}

TEST_CASE("a source repeating none does not clear another source's target") {
    Session s = session();
    s.select(Source::Console, std::nullopt);
    s.select(Source::Browser, cs("BAW31A"));
    s.select(Source::Console, std::nullopt);
    CHECK(s.intent()->target == cs("BAW31A"));
}

TEST_CASE("a source's first report of none is a change") {
    Session s = session();
    s.select(Source::Browser, cs("BAW31A"));
    s.select(Source::Console, std::nullopt);
    CHECK_FALSE(s.intent()->target.has_value());
}

TEST_CASE("a source changing its selection takes the target") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.select(Source::Browser, cs("BAW31A"));
    s.select(Source::EuroScope, cs("RYR89SB"));
    CHECK(s.intent()->target == cs("RYR89SB"));
}

TEST_CASE("selecting nothing clears the target") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.select(Source::Console, std::nullopt);
    CHECK_FALSE(s.intent()->target.has_value());
}

TEST_CASE("selecting nothing is a selection with no target") {
    Session s = session();
    s.select(Source::Console, std::nullopt);
    CHECK_FALSE(s.selection()->target.has_value());
}

TEST_CASE("selecting nothing records which source made it") {
    Session s = session();
    s.select(Source::Console, std::nullopt);
    CHECK(s.selection()->source == Source::Console);
}

TEST_CASE("selecting the current target from another source keeps following it") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kInRangeM, kT0);
    s.select(Source::Browser, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("EZY41PR"));
}

// --- Sources going away (ADR 0009)

TEST_CASE("a source going away clears the selection it made") {
    Session s = session();
    s.select(Source::Browser, cs("EZY41PR"));
    s.sourceGone(Source::Browser);
    CHECK_FALSE(s.selection().has_value());
}

TEST_CASE("a source going away leaves a selection another source made") {
    Session s = session();
    s.select(Source::Browser, cs("BAW31A"));
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.sourceGone(Source::Browser);
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("a source that comes back and reports its old selection takes the target") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.sourceGone(Source::EuroScope);
    s.select(Source::EuroScope, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("a source that comes back follows its old selection even if it had been dropped") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.sourceGone(Source::EuroScope);
    s.select(Source::EuroScope, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("after a source goes away, another source selecting its dropped aircraft follows it") {
    Session s = session();
    s.select(Source::Browser, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.sourceGone(Source::Browser);
    s.select(Source::EuroScope, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("EZY41PR"));
}

// --- Out of range (issue #11)

TEST_CASE("a target beyond the range moving away is dropped") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    CHECK_FALSE(s.intent()->target.has_value());
}

TEST_CASE("a dropped target is shown as out of range") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    CHECK(selectedOutOfRange(s));
}

TEST_CASE("a dropped target is still shown as the selection") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    CHECK(selectedCallsign(s) == cs("EZY41PR"));
}

TEST_CASE("a target in range is followed") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kInRangeM, kT0);
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("a target exactly at the range is followed") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 5 * 1852.0 - 1000, kT0);
    s.targetRange(cs("EZY41PR"), 5 * 1852.0, kT0 + kRangeTrendWindow);
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("a range that isn't a number drops the target") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kNaN, kT0);
    CHECK_FALSE(s.intent()->target.has_value());
}

TEST_CASE("a range report for another aircraft is ignored") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("BAW31A"));
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("a range report with nothing selected changes nothing") {
    Session s = session();
    dropForRange(s, cs("BAW31A"));
    CHECK_FALSE(s.selection().has_value());
}

TEST_CASE("a dropped target that comes back in range stays dropped") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kInRangeM, kT0 + 10s);
    CHECK_FALSE(s.intent()->target.has_value());
}

TEST_CASE("another source selecting the dropped aircraft leaves it dropped") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.select(Source::Browser, cs("EZY41PR"));
    CHECK_FALSE(s.intent()->target.has_value());
}

TEST_CASE("another source selecting the dropped aircraft is recorded as making the selection") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.select(Source::Browser, cs("EZY41PR"));
    CHECK(s.selection()->source == Source::Browser);
}

TEST_CASE("a repeated report of a dropped aircraft after another selection stays dropped") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.select(Source::Browser, cs("BAW31A"));
    s.select(Source::EuroScope, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("BAW31A"));
}

TEST_CASE("selecting a different aircraft after a drop follows it") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.select(Source::EuroScope, cs("BAW31A"));
    CHECK(s.intent()->target == cs("BAW31A"));
}

TEST_CASE("selecting a different aircraft after a drop is not out of range") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.select(Source::EuroScope, cs("BAW31A"));
    CHECK_FALSE(selectedOutOfRange(s));
}

TEST_CASE("clearing the selection and then reselecting the dropped aircraft follows it") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.select(Source::EuroScope, std::nullopt);
    s.select(Source::EuroScope, cs("EZY41PR"));
    CHECK(s.intent()->target == cs("EZY41PR"));
}

// --- Closing in or moving away

TEST_CASE("a target beyond the range is followed until it is seen moving away") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kOutOfRangeM, kT0);
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("a target beyond the range that is closing in is followed") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kOutOfRangeM, kT0);
    s.targetRange(cs("EZY41PR"), kOutOfRangeM - 500, kT0 + kRangeTrendWindow);
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("a target beyond the range that barely moves is followed") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kOutOfRangeM, kT0);
    s.targetRange(cs("EZY41PR"), kOutOfRangeM + kMovingAwayM, kT0 + kRangeTrendWindow);
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("moving away is judged over the whole window") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kOutOfRangeM, kT0);
    s.targetRange(cs("EZY41PR"), kOutOfRangeM + 1000, kT0 + kRangeTrendWindow - 1ms);
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("a target moving away within the range is followed") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kInRangeM - 1000, kT0);
    s.targetRange(cs("EZY41PR"), kInRangeM, kT0 + kRangeTrendWindow);
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("a target flying out of the range while moving away is dropped") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kInRangeM, kT0);
    s.targetRange(cs("EZY41PR"), kOutOfRangeM, kT0 + kRangeTrendWindow);
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("the trend is measured from the latest reading once a window has passed") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kOutOfRangeM + 2000, kT0);
    s.targetRange(cs("EZY41PR"), kOutOfRangeM, kT0 + kRangeTrendWindow);
    s.targetRange(cs("EZY41PR"), kOutOfRangeM + 1000, kT0 + 2 * kRangeTrendWindow);
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("a dropped target that keeps moving away stays dropped") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kOutOfRangeM + 2000, kT0 + 2 * kRangeTrendWindow);
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("a new selection doesn't inherit the last target's readings") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kInRangeM, kT0);
    s.select(Source::EuroScope, cs("BAW31A"));
    s.targetRange(cs("BAW31A"), kOutOfRangeM, kT0 + kRangeTrendWindow);
    CHECK(s.followed() == cs("BAW31A"));
}

TEST_CASE("an endless range drops the target") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), std::numeric_limits<double>::infinity(), kT0);
    CHECK_FALSE(s.followed().has_value());
}

// --- Choosing (the console's track)

TEST_CASE("choosing the dropped aircraft follows it again") {
    Session s = session();
    s.select(Source::Console, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.choose(Source::Console, cs("EZY41PR"));
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("choosing the dropped aircraft measures it afresh") {
    Session s = session();
    s.select(Source::Console, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.choose(Source::Console, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), kOutOfRangeM + 5000, kT0 + 10s);
    CHECK(s.followed() == cs("EZY41PR"));
}

TEST_CASE("the same source repeating the aircraft it chose is not a new choice") {
    Session s = session();
    s.choose(Source::Console, cs("EZY41PR"));
    dropForRange(s, cs("EZY41PR"));
    s.select(Source::Console, cs("EZY41PR"));
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("after a choice, the source selecting its earlier aircraft again is a change") {
    Session s = session();
    s.select(Source::Console, cs("BAW31A"));
    s.choose(Source::Console, cs("EZY41PR"));
    s.select(Source::Console, cs("BAW31A"));
    CHECK(s.followed() == cs("BAW31A"));
}

TEST_CASE("choosing records which source chose") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.choose(Source::Console, cs("EZY41PR"));
    CHECK(s.selection()->source == Source::Console);
}

TEST_CASE("choosing none clears another source's aircraft even if the source chose none before") {
    Session s = session();
    s.chooseNone(Source::Console);
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.chooseNone(Source::Console);
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("choosing none records which source chose") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.chooseNone(Source::Console);
    CHECK(s.selection()->source == Source::Console);
}

// --- The range limit

TEST_CASE("a configured range under the distance follows the target") {
    Session s(kHome, *Range::nauticalMiles(1));
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 1700, kT0);
    s.targetRange(cs("EZY41PR"), 1800, kT0 + kRangeTrendWindow);
    CHECK(s.intent()->target == cs("EZY41PR"));
}

TEST_CASE("a configured range over the distance drops the target") {
    Session s(kHome, *Range::nauticalMiles(1));
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 1900, kT0);
    s.targetRange(cs("EZY41PR"), 2000, kT0 + kRangeTrendWindow);
    CHECK_FALSE(s.intent()->target.has_value());
}

TEST_CASE("the standard range is 5 NM") { CHECK(Range::standard().metres() == doctest::Approx(9260)); }

TEST_CASE("a range of 5 NM is allowed") {
    CHECK(Range::nauticalMiles(5).value_or(Range::standard()).metres() == doctest::Approx(9260));
}

TEST_CASE("a range is allowed from 1 to 20 NM") {
    CHECK(Range::nauticalMiles(1).value_or(Range::standard()).metres() == doctest::Approx(1852));
    CHECK(Range::nauticalMiles(20).value_or(Range::standard()).metres() == doctest::Approx(37040));
    CHECK_FALSE(Range::nauticalMiles(0.99).has_value());
    CHECK_FALSE(Range::nauticalMiles(20.01).has_value());
}

namespace {

// A session with a 1 NM range that has dropped EZY41PR at 2000 m.
Session dropped() {
    Session s(kHome, *Range::nauticalMiles(1));
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 1900, kT0);
    s.targetRange(cs("EZY41PR"), 2000, kT0 + kRangeTrendWindow);
    return s;
}

}  // namespace

TEST_CASE("a longer range follows a dropped target again, and drops it beyond the new range") {
    Session s = dropped();
    CHECK(s.setRange(*Range::nauticalMiles(2)));
    CHECK(s.followed() == cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 3600, kT0 + 2 * kRangeTrendWindow);
    CHECK(s.followed() == cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 3800, kT0 + 3 * kRangeTrendWindow);
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("a range that isn't longer leaves a dropped target dropped") {
    Session s = dropped();
    CHECK_FALSE(s.setRange(*Range::nauticalMiles(1)));
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("a shorter range drops a target beyond it once it moves away") {
    Session s = session();
    s.select(Source::EuroScope, cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 1900, kT0);
    CHECK_FALSE(s.setRange(*Range::nauticalMiles(1)));
    CHECK(s.followed() == cs("EZY41PR"));
    s.targetRange(cs("EZY41PR"), 2000, kT0 + kRangeTrendWindow);
    CHECK_FALSE(s.followed().has_value());
}

TEST_CASE("a range of 0 is rejected") { CHECK_FALSE(Range::nauticalMiles(0).has_value()); }

TEST_CASE("a negative range is rejected") { CHECK_FALSE(Range::nauticalMiles(-1).has_value()); }

TEST_CASE("a range that isn't a number is rejected") { CHECK_FALSE(Range::nauticalMiles(kNaN).has_value()); }
