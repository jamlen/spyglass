#include <doctest/doctest.h>

#include "spyglass/rig/wingspans.h"

using spyglass::rig::wingspanOfType;

TEST_CASE("an A380's type gives its wingspan") { CHECK(wingspanOfType("A388") == 79.8); }

TEST_CASE("the first type in the table is found") { CHECK(wingspanOfType("A124") == 73.3); }

TEST_CASE("the last type in the table is found") { CHECK(wingspanOfType("SR22") == 11.7); }

TEST_CASE("a type in lower case is found") { CHECK(wingspanOfType("b77w") == 64.8); }

TEST_CASE("a type not in the table gives no wingspan") { CHECK_FALSE(wingspanOfType("ZZZZ").has_value()); }

TEST_CASE("an empty type gives no wingspan") { CHECK_FALSE(wingspanOfType("").has_value()); }

TEST_CASE("a type is matched whole, not by its start") { CHECK_FALSE(wingspanOfType("A38").has_value()); }

TEST_CASE("a type designator is upper-cased and stripped of other characters") {
    CHECK(spyglass::rig::icaoTypeDesignator(" a38-8 ") == "A388");
}

TEST_CASE("one character isn't a type designator") {
    CHECK_FALSE(spyglass::rig::icaoTypeDesignator("A").has_value());
}

TEST_CASE("two characters are a type designator") { CHECK(spyglass::rig::icaoTypeDesignator("C5") == "C5"); }

TEST_CASE("five characters aren't a type designator") {
    CHECK_FALSE(spyglass::rig::icaoTypeDesignator("A320N").has_value());
}
