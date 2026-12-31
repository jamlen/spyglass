// Flight plans from VATSIM's public data: reading it, and when it is downloaded (ADR 0015).
#include <doctest/doctest.h>

#include "spyglass/vatsim/plans.h"

using namespace spyglass::vatsim;
using namespace std::chrono_literals;

namespace {

const Clock::time_point t0{1h};
const std::string kFeed = R"({"general":{"version":3},"pilots":[
  {"cid":1,"callsign":"UAE73N","flight_plan":{"aircraft_short":"A388","departure":"OMDB","arrival":"OTHH"}},
  {"cid":2,"callsign":"baw-1a","flight_plan":{"aircraft_short":"B77W/H","departure":"egll","arrival":""}},
  {"cid":3,"callsign":"GABCD","flight_plan":null},
  {"cid":4,"callsign":"EZY1"},
  {"cid":5,"callsign":"EZY2","flight_plan":{"departure":7}},
  {"cid":6,"callsign":null,"flight_plan":{}}, 7]})";

Plans plans() { return std::get<Plans>(parsePlans(kFeed)); }

// Asks for `callsign` and downloads the feed at `now`.
Lookup fetchedFor(const char* callsign) {
    Lookup l;
    l.answer(callsign, t0);
    REQUIRE(l.due(t0));
    l.downloaded(parsePlans(kFeed), t0 + 1s);
    return l;
}

}  // namespace

TEST_CASE("the feed gives each pilot's route and type") {
    CHECK(plans().at("UAE73N") == Plan{"OMDB", "OTHH", "A388"});
}
TEST_CASE("callsigns and codes are normalised, and what isn't a code is left out") {
    CHECK(plans().at("BAW1A") == Plan{"EGLL", "", ""});
    CHECK(plans().at("EZY2") == Plan{});
}
TEST_CASE("a pilot without a plan is left out") {
    CHECK(plans().size() == 3);
    CHECK_FALSE(plans().contains("GABCD"));
}
TEST_CASE("data that isn't the feed is refused") {
    for (const char* bad : {"", "<html>", "[]", "{}", R"({"pilots":{}})"}) {
        CAPTURE(bad);
        CHECK(std::holds_alternative<Failure>(parsePlans(bad)));
    }
}

TEST_CASE("nothing is downloaded until a plan is wanted") {
    Lookup l;
    CHECK_FALSE(l.due(t0));
    CHECK(std::holds_alternative<Looking>(l.answer("UAE73N", t0)));
    CHECK(l.due(t0));
    CHECK_FALSE(l.due(t0));  // it is running
}
TEST_CASE("a plan is found, and kept without another download") {
    Lookup l = fetchedFor("UAE73N");
    CHECK(std::get<Plan>(l.answer("UAE73N", t0 + 2s)).destination == "OTHH");
    CHECK(std::get<Plan>(l.answer("UAE73N", t0 + 3h)).destination == "OTHH");
    CHECK_FALSE(l.due(t0 + 3h));
}
TEST_CASE("another aircraft is looked up in data still fresh, and downloaded for when it isn't") {
    Lookup l = fetchedFor("UAE73N");
    CHECK(std::get<Plan>(l.answer("BAW1A", t0 + 30s)).origin == "EGLL");
    CHECK(std::holds_alternative<Looking>(l.answer("UAE73N", t0 + 10min)));
    CHECK(l.due(t0 + 10min));
}
TEST_CASE("an aircraft without a plan is looked up again, but not at once") {
    Lookup l = fetchedFor("GABCD");
    CHECK(std::holds_alternative<NoPlan>(l.answer("GABCD", t0 + 2s)));
    CHECK_FALSE(l.due(t0 + kRetryAfter - 1ms));
    CHECK(std::holds_alternative<NoPlan>(l.answer("GABCD", t0 + 2min)));
    CHECK(l.due(t0 + 2min));
    CHECK(std::holds_alternative<NoPlan>(l.answer("GABCD", t0 + 2min + 1s)));
}
TEST_CASE("a failure is told, and tried again later") {
    Lookup l;
    l.answer("UAE73N", t0);
    CHECK(l.due(t0));
    l.downloaded(Failure{"no network"}, t0 + 1s);
    CHECK(std::get<Failure>(l.answer("UAE73N", t0 + 2s)).detail == "no network");
    CHECK_FALSE(l.due(t0 + 2s));
    l.answer("UAE73N", t0 + kRetryAfter);
    CHECK(l.due(t0 + kRetryAfter));
    l.downloaded(parsePlans("not json"), t0 + 61s);
    CHECK(std::holds_alternative<Failure>(l.answer("UAE73N", t0 + 62s)));
    CHECK(l.due(t0 + 2min));
    l.downloaded(parsePlans(kFeed), t0 + 121s);
    CHECK(std::holds_alternative<Plan>(l.answer("UAE73N", t0 + 122s)));
}

TEST_CASE("the aircraft near the camera are looked up in the data there is") {
    Lookup l;
    CHECK(l.find("UAE73N") == nullptr);
    l.wantNear(t0);
    REQUIRE(l.due(t0));
    l.downloaded(parsePlans(kFeed), t0);
    REQUIRE(l.find("UAE73N"));
    CHECK(l.find("UAE73N")->destination == "OTHH");
    CHECK(l.find("PARKED") == nullptr);
}
TEST_CASE("the data for the aircraft near the camera is renewed only now and then") {
    Lookup l;
    l.wantNear(t0);
    REQUIRE(l.due(t0));
    l.downloaded(parsePlans(kFeed), t0);
    l.wantNear(t0 + kFreshForNear - 1s);
    CHECK_FALSE(l.due(t0 + kFreshForNear - 1s));
    l.wantNear(t0 + kFreshForNear);
    CHECK(l.due(t0 + kFreshForNear));
}
TEST_CASE("nothing more is downloaded once no plan is asked for") {
    Lookup l;
    l.wantNear(t0);
    REQUIRE(l.due(t0));
    l.downloaded(Failure{"timed out"}, t0 + 1s);
    CHECK_FALSE(l.due(t0 + 10min));
}

TEST_CASE("the wake category is read from ICAO's form") {
    CHECK(wakeCategory("B738/M-SDE2E3FGIRWY/LB1") == "M");
    CHECK(wakeCategory("A388/J-SADE2E3/LB1") == "J");
    CHECK(wakeCategory("C172/L") == "L");
    for (const char* none : {"", "B738", "B738/", "B738/L1", "H/B744/L-X", "B738/G"}) {
        CAPTURE(none);
        CHECK(wakeCategory(none).empty());
    }
    const auto plans = std::get<Plans>(
        parsePlans(R"({"pilots":[{"callsign":"BAW1","flight_plan":{"aircraft":"B77W/H-S/C"}}]})"));
    CHECK(plans.at("BAW1").wake == "H");
}

TEST_CASE("the radio callsign is read however pilots write it") {
    // All from the feed on 28 December 2026.
    const std::pair<const char*, const char*> written[] = {
        {"CALLSIGN/HOLIDAY WEB/WWW.FLYHOLIDAY-AIRLINES.COM - AN OPERAT", "HOLIDAY"},
        {"CALLSIGN/SMART CAT RMK/ TTWSCVA.COM /V/", "SMART CAT"},
        {"CALLSIGN \"SKYWAYS\"//WWW.FLYUK.AERO//FLY2 LIVERY// /V/", "SKYWAYS"},
        {"&& CALLSIGN IS WALKER && VISIT US AT WALKERAIR.US /V/", "WALKER"},
        {"CALLSIGN // AIR ALGERIE /V/", "AIR ALGERIE"},
        {"CALLSIGN AIR DASH OPR AIRDASH VIRTUAL FLYAIRDASH.COM /V/", "AIR DASH"},
        {"CALLSIGN COFFEE WEB,NAPULEVOLA.IT CS,COFFEE SIMBRIEF /V/", "COFFEE"},
        {"CALLSIGN WORLD FLIGHT 2026, ROUTE SCEL -SCIP", "WORLD FLIGHT"},
        {"CALLSIGN MED-TRANS 27/V/", "MED-TRANS"},
        {"CALLSIGN FINNFORCE DIPLO CLEARANCE 2611016 ES 300 069", "FINNFORCE"},
        {"CALLSIGN PAN-AFRICAN OR PANAF /V/", "PAN-AFRICAN"},
        {"CALLSIGN=FLYING HUMMUS SQUAWK=6767 SIMBRIEF /V/", "FLYING HUMMUS"},
        {"CS/LEIPZIG AIR/LEIPZIG AIR/CARGO /V/", "LEIPZIG AIR"},
        {"CS/HOLIDAY VATSIMVA/FLYHOLIDAY AIRLINES ICAO/FHA", "HOLIDAY"},
        {"CS/POWAIR TWITCH.TV/POWIEDE /V/", "POWAIR"},
        {"CS=GRIFFIN=BAVIRTUAL WEB=BAVIRTUAL.CO.UK /V/", "GRIFFIN"},
        {"CS=JET COAST ||| EAST COAST AVIATION ||| FLYJETCARD.IO /V/", "JET COAST"},
        {"CS / CHRISTOPH // /V/", "CHRISTOPH"},
        {"CS CANADIAN/OPR NCAS/TCAS /V/", "CANADIAN"},
        {"CS ELMOX VJETOPS.COM CHARTER FLIGHT PAX /V/", "ELMOX"},
        {"RTF=JERRYCARGO EPKT STANDS 86 87 88 EGSS STANDS A1", "JERRYCARGO"},
        {"PBN/A1 cs/holiday", "HOLIDAY"},
    };
    for (const auto& [remarks, name] : written) {
        CAPTURE(remarks);
        CHECK(radioCallsign(remarks) == name);
    }
}
TEST_CASE("a marker with no name after it is passed over") {
    CHECK(radioCallsign("CS RVR/550 RMK/TCAS CS/HOLIDAY VATSIMVA/") == "HOLIDAY");
    CHECK(radioCallsign("CS RMK/CS/SPANTAX /V/") == "SPANTAX");
    for (const char* none : {"", "CS", "CS /V/", "CS RVR/550 RMK/TCAS IVAOVA GCC VIRTUALS", "CALLSIGN 1234",
                             "RMK/TCAS AGCS EQUIPPED NRP USA", "SEL/EKCS OPR/IJA", "OPR/BAW PER/C /V/"}) {
        CAPTURE(none);
        CHECK(radioCallsign(none).empty());
    }
}
TEST_CASE("the feed gives a radio callsign, but not the callsign's own code") {
    const auto radio = [](std::string remarks) {
        return std::get<Plans>(parsePlans(R"({"pilots":[{"callsign":"EAG12","flight_plan":{"remarks":)" +
                                          remarks + "}}]}"))
            .at("EAG12")
            .radioCallsign;
    };
    CHECK(radio(R"("CS=EAGLE /V/")") == "EAGLE");
    CHECK(radio(R"("CS=EAG VATSIMVA=EAGLE")") == "");
    CHECK(radio("7") == "");
}
TEST_CASE("the operator is read from the remarks when it is a code") {
    CHECK(operatorCode("PBN/A1 OPR/BAW PER/C RVR/075") == "BAW");
    CHECK(operatorCode("opr/baw") == "BAW");
    for (const char* none : {"", "OPR/", "OPR/AIRDASH VIRTUAL", "OPR/BA2", "OPR/VA.COM", "XOPR/BAW"}) {
        CAPTURE(none);
        CHECK(operatorCode(none).empty());
    }
}
