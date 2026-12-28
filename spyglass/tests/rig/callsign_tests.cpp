#include <doctest/doctest.h>

#include "spyglass/rig/callsign.h"

using spyglass::rig::Callsign;

TEST_CASE("a callsign ignores spaces, hyphens and case") {
    const auto callsign = Callsign::parse("baw-771 c");
    REQUIRE(callsign.has_value());
    CHECK(callsign->value() == "BAW771C");
}

TEST_CASE("callsigns that differ only in spacing and case are equal") {
    const auto spaced = Callsign::parse("ezy 41pr");
    REQUIRE(spaced.has_value());
    CHECK(*spaced == *Callsign::parse("EZY41PR"));
}

TEST_CASE("callsigns that differ are not equal") {
    CHECK_FALSE(*Callsign::parse("BAW1") == *Callsign::parse("BAW11"));
}

TEST_CASE("an empty callsign is rejected") { CHECK_FALSE(Callsign::parse("").has_value()); }

TEST_CASE("a callsign of only spaces and hyphens is rejected") {
    CHECK_FALSE(Callsign::parse(" - ").has_value());
}

TEST_CASE("a callsign with punctuation is rejected") { CHECK_FALSE(Callsign::parse("BAW!71").has_value()); }

TEST_CASE("a callsign with a tab is rejected") { CHECK_FALSE(Callsign::parse("BAW\t771").has_value()); }

TEST_CASE("a callsign with an underscore is rejected") {
    CHECK_FALSE(Callsign::parse("BAW_771").has_value());
}

TEST_CASE("a callsign with a non-ASCII letter is rejected") {
    CHECK_FALSE(Callsign::parse("BAW\xC3\x9C").has_value());
}
