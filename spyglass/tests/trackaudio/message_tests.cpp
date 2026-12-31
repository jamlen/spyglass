// TrackAudio's messages (ADR 0023), as its SDK sends them.
#include <doctest/doctest.h>

#include "spyglass/trackaudio/message.h"

using namespace spyglass;
using trackaudio::Bad;
using trackaudio::Ignored;
using trackaudio::parse;

TEST_CASE("an aircraft's transmission begins and ends") {
    const auto began = std::get<session::Transmission>(parse(
        R"({"type":"kRxBegin","value":{"activeTransmitters":["AFR001"],"callsign":"AFR001","pFrequencyHz":123000000}})"));
    CHECK(began.callsign.value() == "AFR001");
    CHECK(began.frequencyHz == 123000000);
    CHECK(began.began);
    const auto ended = std::get<session::Transmission>(
        parse(R"({"type":"kRxEnd","value":{"callsign":"AFR001","pFrequencyHz":123000000}})"));
    CHECK_FALSE(ended.began);
}

TEST_CASE("controllers, ATIS and other messages are ignored") {
    for (const char* text :
         {R"({"type":"kRxBegin","value":{"callsign":"EGLL_N_TWR","pFrequencyHz":118505000}})",
          R"({"type":"kRxBegin","value":{"callsign":"EGLL_ATIS","pFrequencyHz":128080000}})",
          R"({"type":"kTxBegin","value":{}})",
          R"({"type":"kFrequencyStateUpdate","value":{"rx":[],"tx":[],"xc":[]}})"}) {
        CAPTURE(text);
        CHECK(std::holds_alternative<Ignored>(parse(text)));
    }
}

TEST_CASE("a message that isn't as it should be is bad") {
    for (const char* text : {"", "hello", "[]", "{}", R"({"type":1})", R"({"type":"kRxBegin"})",
                             R"({"type":"kRxBegin","value":{}})",
                             R"({"type":"kRxBegin","value":{"callsign":7,"pFrequencyHz":123000000}})",
                             R"({"type":"kRxEnd","value":{"callsign":"AFR001","pFrequencyHz":"123"}})"}) {
        CAPTURE(text);
        CHECK(std::holds_alternative<Bad>(parse(text)));
    }
}
