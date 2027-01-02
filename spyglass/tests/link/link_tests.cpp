// The intent link's boundary (ADR 0002 rules 4 and 5, ADR 0011).
#include <doctest/doctest.h>

#include <string>

#include "spyglass/link/link.h"

using namespace spyglass;
using link::ParseError;

namespace {

const std::string kView =
    R"({"latDeg":51.154355,"lonDeg":-0.183988,"altM":106.1,"headingDeg":269,"pitchDeg":-5,"zoom":2})";

const std::string kNoNudge = R"("nudge":{"rightShare":0,"upShare":0})";
const std::string kNoKeys =
    R"("keys":{"lookLeft":0,"lookRight":0,"lookUp":0,"lookDown":0,"zoomIn":0,"zoomOut":0})";

std::string intent(const std::string& extra = R"("target":"EZY41PR")") {
    return R"({"v":2,"type":"intent","seq":7,"hold":true,"acquireId":2,"autoZoom":null,)" + kNoNudge +
           R"(,"view":)" + kView + "," + extra + "}";
}

std::string state(const std::string& extra = R"("camera":"held")", const std::string& keys = kNoKeys) {
    return R"({"v":2,"type":"xplaneState","seq":3,"appliedSeq":7,"acquireId":2,"view":)" + kView + "," +
           keys + "," + extra + "}";
}

template <class T>
std::optional<ParseError> errorOf(const link::Parsed<T>& parsed) {
    if (const auto* e = std::get_if<link::LinkError>(&parsed)) return e->error;
    return std::nullopt;
}

}  // namespace

TEST_CASE("an intent parses") {
    CHECK(std::get<protocol::Intent>(link::parseIntent(intent())).target == "EZY41PR");
}

TEST_CASE("an intent's view parses") {
    CHECK(std::get<protocol::Intent>(link::parseIntent(intent())).view->headingDeg == doctest::Approx(269));
}

TEST_CASE("an intent without a target has none") {
    CHECK_FALSE(std::get<protocol::Intent>(link::parseIntent(intent(R"("target":null)"))).target.has_value());
}

TEST_CASE("an intent may leave the target out") {
    CHECK_FALSE(std::get<protocol::Intent>(link::parseIntent(intent(R"("hold":true)"))).target.has_value());
}

TEST_CASE("an intent without a view has none") {
    const std::string text = R"({"v":2,"type":"intent","seq":1,"hold":true,"acquireId":1,"autoZoom":null,)" +
                             kNoNudge + R"(,"view":null})";
    CHECK_FALSE(std::get<protocol::Intent>(link::parseIntent(text)).view.has_value());
}

TEST_CASE("a datagram that isn't JSON is rejected") {
    CHECK(errorOf(link::parseIntent("track EZY41PR")) == ParseError::NotJson);
}

TEST_CASE("another protocol version is rejected as a version mismatch") {
    CHECK(errorOf(link::parseIntent(R"({"v":1,"type":"intent","seq":1})")) == ParseError::Version);
}

TEST_CASE("a latitude beyond the pole fails the schema") {
    std::string text = intent();
    text.replace(text.find("51.154355"), 9, "91");
    CHECK(errorOf(link::parseIntent(text)) == ParseError::Schema);
}

TEST_CASE("an intent without autoZoom fails the schema") {
    CHECK(errorOf(link::parseIntent(R"({"v":2,"type":"intent","seq":1,"hold":true,"acquireId":1})")) ==
          ParseError::Schema);
}

// An intent with `"autoZoom":null` replaced by `"autoZoom":<share>`.
std::string autoZoomIntent(const std::string& share) {
    std::string text = intent();
    const std::string off = R"("autoZoom":null)";
    text.replace(text.find(off), off.size(), R"("autoZoom":)" + share);
    return text;
}

TEST_CASE("an intent's autoZoom share parses") {
    CHECK(std::get<protocol::Intent>(link::parseIntent(autoZoomIntent("0.65"))).autoZoom == 0.65);
}

TEST_CASE("an intent's autoZoom of null is off") {
    CHECK_FALSE(std::get<protocol::Intent>(link::parseIntent(intent())).autoZoom.has_value());
}

TEST_CASE("an intent's cutToTarget parses, and may be left out") {
    std::string text = intent();
    CHECK_FALSE(std::get<protocol::Intent>(link::parseIntent(text)).cutToTarget.has_value());
    const std::string off = R"("autoZoom":null)";
    text.replace(text.find(off), off.size(), off + R"(,"cutToTarget":true)");
    CHECK(std::get<protocol::Intent>(link::parseIntent(text)).cutToTarget == true);
}

TEST_CASE("an autoZoom share of the whole width parses") {
    CHECK(std::get<protocol::Intent>(link::parseIntent(autoZoomIntent("1"))).autoZoom == 1);
}

TEST_CASE("an autoZoom share over the whole width fails the schema") {
    CHECK(errorOf(link::parseIntent(autoZoomIntent("1.01"))) == ParseError::Schema);
}

TEST_CASE("an autoZoom share of 0 fails the schema") {
    CHECK(errorOf(link::parseIntent(autoZoomIntent("0"))) == ParseError::Schema);
}

TEST_CASE("an intent without a nudge fails the schema") {
    std::string text = intent();
    text.erase(text.find(kNoNudge), kNoNudge.size() + 1);
    CHECK(errorOf(link::parseIntent(text)) == ParseError::Schema);
}

TEST_CASE("an intent's nudge parses") {
    std::string text = intent();
    text.replace(text.find(kNoNudge), kNoNudge.size(), R"("nudge":{"rightShare":0.25,"upShare":-0.1})");
    CHECK(std::get<protocol::Intent>(link::parseIntent(text)).nudge.rightShare == 0.25);
}

TEST_CASE("a nudge past the view's edge fails the schema") {
    std::string text = intent();
    text.replace(text.find(kNoNudge), kNoNudge.size(), R"("nudge":{"rightShare":0.6,"upShare":0})");
    CHECK(errorOf(link::parseIntent(text)) == ParseError::Schema);
}

TEST_CASE("a state's key counts parse") {
    const std::string keys =
        R"("keys":{"lookLeft":3,"lookRight":0,"lookUp":0,"lookDown":0,"zoomIn":1,"zoomOut":0})";
    CHECK(std::get<protocol::XplaneState>(link::parseXplaneState(state(R"("camera":"held")", keys)))
              .keys.lookLeft == 3);
}

TEST_CASE("a state without key counts fails the schema") {
    std::string text = state();
    text.erase(text.find(kNoKeys), kNoKeys.size() + 1);
    CHECK(errorOf(link::parseXplaneState(text)) == ParseError::Schema);
}

TEST_CASE("a negative key count fails the schema") {
    const std::string keys =
        R"("keys":{"lookLeft":-1,"lookRight":0,"lookUp":0,"lookDown":0,"zoomIn":0,"zoomOut":0})";
    CHECK(errorOf(link::parseXplaneState(state(R"("camera":"held")", keys))) == ParseError::Schema);
}

TEST_CASE("an intent without hold fails the schema") {
    CHECK(errorOf(link::parseIntent(R"({"v":2,"type":"intent","seq":1,"acquireId":1,"autoZoom":null})")) ==
          ParseError::Schema);
}

TEST_CASE("a state message is not an intent") {
    CHECK(errorOf(link::parseIntent(state())) == ParseError::Schema);
}

TEST_CASE("a datagram over 8 KiB is rejected") {
    CHECK(errorOf(link::parseIntent(intent(R"("pad":")" + std::string(8200, 'x') + "\""))) ==
          ParseError::TooLarge);
}

TEST_CASE("an encoded intent parses back") {
    const protocol::Intent sent{.acquireId = 3,
                                .autoZoom = std::nullopt,
                                .hold = true,
                                .nudge = {},
                                .seq = 9,
                                .target = std::string("BAW31A"),
                                .type = protocol::IntentType::INTENT,
                                .v = 2,
                                .view = std::nullopt};
    CHECK(std::get<protocol::Intent>(link::parseIntent(link::encode(sent))).target == "BAW31A");
}

TEST_CASE("a state parses") {
    CHECK(std::get<protocol::XplaneState>(link::parseXplaneState(state())).camera ==
          protocol::CameraHold::HELD);
}

TEST_CASE("a state's target parses") {
    const auto parsed = link::parseXplaneState(
        state(R"("camera":"held","cameraAt":null,"target":{"callsign":"EZY41PR","state":"notFound"})"));
    CHECK(std::get<protocol::XplaneState>(parsed).target->state == protocol::TargetState::NOT_FOUND);
}

TEST_CASE("a state with a heading of 360 fails the schema") {
    std::string text = state();
    text.replace(text.find("269"), 3, "360");
    CHECK(errorOf(link::parseXplaneState(text)) == ParseError::Schema);
}

TEST_CASE("an encoded state parses back") {
    const protocol::XplaneState sent{.acquireId = 2,
                                     .appliedSeq = 5,
                                     .camera = protocol::CameraHold::LOST,
                                     .keys = {},
                                     .seq = 4,
                                     .target = std::nullopt,
                                     .type = protocol::XplaneStateType::XPLANE_STATE,
                                     .v = 2,
                                     .view = protocol::View{100, 90, 51, -0.2, 0, 1}};
    CHECK(std::get<protocol::XplaneState>(link::parseXplaneState(link::encode(sent))).camera ==
          protocol::CameraHold::LOST);
}

TEST_CASE("the X-Plane plugin's datagrams are told apart by their type") {
    const protocol::XplaneLabels labels{.flights = {{.callsign = "BAW613", .origin = "EGLL"}},
                                        .night = true,
                                        .seq = 1,
                                        .style = protocol::LabelStyle::RADAR,
                                        .type = protocol::XplaneLabelsType::XPLANE_LABELS,
                                        .v = 2};
    const auto parsed = std::get<link::ToXplane>(link::parseToXplane(link::encode(labels)));
    CHECK(std::get<protocol::XplaneLabels>(parsed).flights.at(0).origin == "EGLL");
    CHECK(std::get<link::LinkError>(link::parseToXplane(R"({"v":9})")).error == ParseError::Version);
    CHECK(std::get<link::LinkError>(link::parseToXplane("nonsense")).error == ParseError::NotJson);
}

TEST_CASE("as many labels as there can be fit a datagram") {
    protocol::XplaneLabels labels{.night = false,
                                  .seq = 1'000'000,
                                  .style = protocol::LabelStyle::CARD,
                                  .type = protocol::XplaneLabelsType::XPLANE_LABELS,
                                  .v = 2};
    for (int i = 0; i < 41; ++i)
        labels.flights.push_back({.aircraftType = "B77W",
                                  .callsign = "ABC10" + std::to_string(10 + i),
                                  .destination = "EGLL",
                                  .operatorCode = "",
                                  .origin = "KJFK",
                                  .radioCallsign = "",
                                  .wake = "H"});
    labels.flights[0].radioCallsign = std::string(64, 'X');
    const std::string datagram = link::encode(labels);
    CHECK(datagram.size() < link::kMaxDatagram * 9 / 10);
    CHECK(std::holds_alternative<link::ToXplane>(link::parseToXplane(datagram)));
}

TEST_CASE("each parse error has its own id") {
    CHECK(link::errorId(ParseError::Schema) == std::string("[LINK-SCHEMA]"));
}

// --- The saved views' file, checked against the saved-views schema

namespace {

std::string savedText(const char* icao, const char* name, const std::string& view) {
    return std::string(R"({"airports":[{"icao":")") + icao + R"(","views":[{"name":")" + name +
           R"(","view":)" + view + "}]}]}";
}

}  // namespace

TEST_CASE("saved views parse") {
    CHECK(std::get<protocol::SavedViews>(link::parseSavedViews(savedText("EGKK", "tower", kView)))
              .airports.at(0)
              .views.at(0)
              .view.latDeg == doctest::Approx(51.154355));
}

TEST_CASE("a saved view outside the view schema is rejected") {
    CHECK(
        errorOf(link::parseSavedViews(savedText(
            "EGKK", "tower", R"({"latDeg":91,"lonDeg":0,"altM":0,"headingDeg":0,"pitchDeg":0,"zoom":1})"))) ==
        ParseError::Schema);
}

TEST_CASE("a saved view's airport that isn't an ICAO is rejected") {
    CHECK(errorOf(link::parseSavedViews(savedText("egkk", "tower", kView))) == ParseError::Schema);
}

TEST_CASE("a saved view's name with a space is rejected") {
    CHECK(errorOf(link::parseSavedViews(savedText("EGKK", "the tower", kView))) == ParseError::Schema);
}

TEST_CASE("the old file of one view per place is rejected") {
    CHECK(errorOf(link::parseSavedViews(std::string(R"({"views":[)") + kView + "]}")) == ParseError::Schema);
}

TEST_CASE("encoded saved views parse back the same") {
    const protocol::SavedViews saved{
        {protocol::AirportViews{
            "tower", "EGKK", {{"tower", protocol::View{106.1, 269, 51.154355, -0.183988, -5, 2}}}}},
        std::nullopt,
        std::nullopt,
        std::nullopt,
        std::nullopt};
    CHECK(std::get<protocol::SavedViews>(link::parseSavedViews(link::encode(saved)))
              .airports.at(0)
              .defaultView == "tower");
}

namespace {

std::string esRequest(const std::string& request) {
    return R"({"v":2,"type":"esRequest","seq":4,"requestId":1765900000001,"request":)" + request + "}";
}

std::string esStatus(const std::string& extra = R"("following":"BAW31A")") {
    return R"({"v":2,"type":"esStatus","seq":9,"answeredId":1765900000001,"messageId":1765800000003,)"
           R"("lines":["following BAW31A"],)" +
           extra + "}";
}

}  // namespace

TEST_CASE("an EuroScope track request parses with its callsign") {
    const auto parsed = link::parseEsRequest(esRequest(R"({"kind":"track","callsign":"BAW31A"})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->callsign == "BAW31A");
}

TEST_CASE("an EuroScope request may carry no request once it was answered") {
    const auto parsed = link::parseEsRequest(esRequest("null"));
    CHECK_FALSE(std::get<protocol::EsRequest>(parsed).request.has_value());
}

TEST_CASE("an EuroScope track request without a callsign fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"track"})"))) == ParseError::Schema);
}

TEST_CASE("an EuroScope acquire request with a callsign fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"acquire","callsign":"BAW31A"})"))) ==
          ParseError::Schema);
}

TEST_CASE("an EuroScope autozoom request parses with its setting") {
    const auto parsed = link::parseEsRequest(esRequest(R"({"kind":"autozoom","autoZoom":"spotter"})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->autoZoom == protocol::EsAutoZoom::SPOTTER);
}

TEST_CASE("an EuroScope cinematic request carries its setting, and no other kind does") {
    const auto parsed = link::parseEsRequest(esRequest(R"({"kind":"cinematic","cinematic":false})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->cinematic == false);
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"cinematic"})"))) == ParseError::Schema);
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"status","cinematic":true})"))) ==
          ParseError::Schema);
}

TEST_CASE("an EuroScope cinematic request may carry a speed within the limits, and no other kind does") {
    const auto parsed =
        link::parseEsRequest(esRequest(R"({"kind":"cinematic","cinematic":true,"panDegPerSecond":60})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->panDegPerSecond == 60);
    for (const char* bad : {R"({"kind":"cinematic","cinematic":true,"panDegPerSecond":9})",
                            R"({"kind":"cinematic","cinematic":true,"panDegPerSecond":121})",
                            R"({"kind":"status","panDegPerSecond":60})"}) {
        CAPTURE(bad);
        CHECK(errorOf(link::parseEsRequest(esRequest(bad))) == ParseError::Schema);
    }
}

TEST_CASE("an EuroScope voice request carries its setting, and no other kind does") {
    const auto parsed = link::parseEsRequest(esRequest(R"({"kind":"voice","voice":true})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->voice == true);
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"voice"})"))) == ParseError::Schema);
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"status","voice":true})"))) ==
          ParseError::Schema);
    const auto timed =
        link::parseEsRequest(esRequest(R"({"kind":"voice","voice":true,"voiceStaySeconds":8})"));
    CHECK(std::get<protocol::EsRequest>(timed).request->voiceStaySeconds == 8);
    for (const char* bad : {R"({"kind":"voice","voice":true,"voiceStaySeconds":0})",
                            R"({"kind":"voice","voice":true,"voiceStaySeconds":61})",
                            R"({"kind":"status","voiceStaySeconds":8})"}) {
        CAPTURE(bad);
        CHECK(errorOf(link::parseEsRequest(esRequest(bad))) == ParseError::Schema);
    }
}

TEST_CASE("an EuroScope rename request carries both names, and no other kind has a new one") {
    const auto parsed =
        link::parseEsRequest(esRequest(R"({"kind":"positionRename","view":"tower","newName":"cab"})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->newName == "cab");
    for (const char* bad :
         {R"({"kind":"positionRename","view":"tower"})", R"({"kind":"positionRename","newName":"cab"})",
          R"({"kind":"positionDelete","view":"tower","newName":"cab"})"}) {
        CAPTURE(bad);
        CHECK(errorOf(link::parseEsRequest(esRequest(bad))) == ParseError::Schema);
    }
}

TEST_CASE("an EuroScope request may carry who transmits") {
    const auto with = [](const char* transmitting) {
        return link::parseEsRequest(
            std::string(R"({"v":2,"type":"esRequest","seq":0,"requestId":1,"transmitting":)") + transmitting +
            "}");
    };
    CHECK(std::get<protocol::EsRequest>(with(R"(["BAW1"])")).transmitting ==
          std::vector<std::string>{"BAW1"});
    CHECK_FALSE(std::get<protocol::EsRequest>(with("null")).transmitting);
    CHECK(errorOf(with(R"(["EGLL_TWR"])")) == ParseError::Schema);
}

TEST_CASE("an EuroScope range request carries a distance within the limits, and no other kind does") {
    const auto parsed = link::parseEsRequest(esRequest(R"({"kind":"range","rangeNm":10})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->rangeNm == 10);
    for (const char* bad : {R"({"kind":"range"})", R"({"kind":"range","rangeNm":0.5})",
                            R"({"kind":"range","rangeNm":21})", R"({"kind":"status","rangeNm":10})"}) {
        CAPTURE(bad);
        CHECK(errorOf(link::parseEsRequest(esRequest(bad))) == ParseError::Schema);
    }
}

TEST_CASE("an EuroScope autozoom request without its setting fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"autozoom"})"))) == ParseError::Schema);
}

TEST_CASE("an EuroScope request of another kind with an autozoom setting fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"reset","autoZoom":"on"})"))) ==
          ParseError::Schema);
}

TEST_CASE("an EuroScope position request parses with its altitude") {
    const auto parsed =
        link::parseEsRequest(esRequest(R"({"kind":"position","latDeg":51.15,"lonDeg":-0.19,"altM":120})"));
    CHECK(std::get<protocol::EsRequest>(parsed).request->altM == 120);
}

TEST_CASE("an EuroScope position request may leave the altitude out") {
    const auto parsed =
        link::parseEsRequest(esRequest(R"({"kind":"position","latDeg":51.15,"lonDeg":-0.19})"));
    CHECK_FALSE(std::get<protocol::EsRequest>(parsed).request->altM.has_value());
}

TEST_CASE("an EuroScope position request without a longitude fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"position","latDeg":51.15})"))) ==
          ParseError::Schema);
}

TEST_CASE("an EuroScope position request beyond the pole fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"position","latDeg":90.5,"lonDeg":0})"))) ==
          ParseError::Schema);
}

TEST_CASE("an EuroScope position request beyond the date line fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"position","latDeg":0,"lonDeg":180.5})"))) ==
          ParseError::Schema);
}

TEST_CASE("an EuroScope request of another kind with an altitude fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"status","altM":120})"))) == ParseError::Schema);
}

TEST_CASE("an EuroScope request of another kind with a latitude fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"status","latDeg":51.15})"))) ==
          ParseError::Schema);
}

TEST_CASE("an EuroScope request of another kind fails the schema") {
    CHECK(errorOf(link::parseEsRequest(esRequest(R"({"kind":"quit"})"))) == ParseError::Schema);
}

TEST_CASE("an encoded EuroScope request parses back") {
    const protocol::EsRequest sent{
        .request = protocol::EsCommand{.callsign = std::nullopt, .kind = protocol::EsRequestKind::NONE},
        .requestId = 1765900000002,
        .seq = 5,
        .type = protocol::EsRequestType::ES_REQUEST,
        .v = link::kVersion};
    const auto parsed = link::parseEsRequest(link::encode(sent));
    CHECK(std::get<protocol::EsRequest>(parsed).request->kind == protocol::EsRequestKind::NONE);
}

TEST_CASE("an EuroScope status parses with the aircraft followed") {
    CHECK(std::get<protocol::EsStatus>(link::parseEsStatus(esStatus())).following == "BAW31A");
}

TEST_CASE("an EuroScope status may follow no aircraft") {
    CHECK_FALSE(std::get<protocol::EsStatus>(link::parseEsStatus(esStatus(R"("following":null)")))
                    .following.has_value());
}

TEST_CASE("an EuroScope status without its lines fails the schema") {
    CHECK(errorOf(link::parseEsStatus(R"({"v":2,"type":"esStatus","seq":1,"answeredId":0,"messageId":1})")) ==
          ParseError::Schema);
}

TEST_CASE("an encoded EuroScope status parses back") {
    const protocol::EsStatus sent{.answeredId = 3,
                                  .following = std::nullopt,
                                  .lines = {"camera released"},
                                  .messageId = 1765800000004,
                                  .seq = 2,
                                  .type = protocol::EsStatusType::ES_STATUS,
                                  .v = link::kVersion};
    const auto parsed = link::parseEsStatus(link::encode(sent));
    CHECK(std::get<protocol::EsStatus>(parsed).lines == std::vector<std::string>{"camera released"});
}

TEST_CASE("an encoded EuroScope request parses back with its flight and label") {
    const protocol::EsRequest sent{
        .flight =
            protocol::EsFlight{
                .aircraftType = std::nullopt, .callsign = "THY1995", .destination = "EGCC", .origin = "LTFM"},
        .request =
            protocol::EsCommand{.kind = protocol::EsRequestKind::LABEL, .label = protocol::EsLabel::ON},
        .requestId = 1765800000004,
        .seq = 2,
        .type = protocol::EsRequestType::ES_REQUEST,
        .v = link::kVersion};
    const auto parsed = std::get<protocol::EsRequest>(link::parseEsRequest(link::encode(sent)));
    CHECK(parsed.flight->destination == "EGCC");
    CHECK(parsed.request->label == protocol::EsLabel::ON);
}

TEST_CASE("a label request without on or off fails the schema") {
    CHECK(errorOf(link::parseEsRequest(
              R"({"v":2,"type":"esRequest","seq":1,"requestId":1,"request":{"kind":"label"}})")) ==
          ParseError::Schema);
}

// --- The browser extension (ADR 0014)

TEST_CASE("a browser selection parses") {
    CHECK(
        std::get<protocol::BrowserSelection>(
            std::get<link::FromBrowser>(link::parseFromBrowser(
                R"({"v":2,"type":"browserSelection","seq":1,"site":"VATSIM Radar","reader":"ok","callsign":"BAW31A"})")))
            .callsign == "BAW31A");
}

TEST_CASE("a browser selection of none parses") {
    CHECK_FALSE(
        std::get<protocol::BrowserSelection>(
            std::get<link::FromBrowser>(link::parseFromBrowser(
                R"({"v":2,"type":"browserSelection","seq":1,"site":null,"reader":"ok","callsign":null})")))
            .callsign.has_value());
}

TEST_CASE("a browser selection that leaves the callsign out is rejected") {
    CHECK(errorOf(link::parseFromBrowser(
              R"({"v":2,"type":"browserSelection","seq":1,"site":null,"reader":"ok"})")) ==
          ParseError::Schema);
}

TEST_CASE("a browser status is sent with its empty fields as null") {
    CHECK(
        link::encode(protocol::BrowserStatus{.airport = std::nullopt,
                                             .answer = std::nullopt,
                                             .at = std::nullopt,
                                             .autoZoom = protocol::EsAutoZoom::ON,
                                             .camera = protocol::BrowserCamera::HELD,
                                             .cameraAt = std::nullopt,
                                             .label = protocol::BrowserLabel::ACTIVE,
                                             .labelNote = std::nullopt,
                                             .reason = std::nullopt,
                                             .seq = 4,
                                             .tracking = "BAW31A",
                                             .type = protocol::BrowserStatusType::BROWSER_STATUS,
                                             .v = 2,
                                             .views = {{90, "EGKK", 51.5, -0.25, "tower"}}}) ==
        R"({"airport":null,"answer":null,"at":null,"autoZoom":"on","camera":"held","cameraAt":null,"label":"active","labelNote":null,"reason":null,"seq":4,"tracking":"BAW31A","type":"browserStatus","v":2,"views":[{"headingDeg":90.0,"icao":"EGKK","latDeg":51.5,"lonDeg":-0.25,"name":"tower"}]})");
}

TEST_CASE("a setting chosen in the browser parses") {
    CHECK(
        std::get<protocol::BrowserRequest>(
            std::get<link::FromBrowser>(link::parseFromBrowser(
                R"({"v":2,"type":"browserRequest","seq":1,"autoZoom":null,"label":"active","hold":null,"load":null,"save":null})")))
            .label == protocol::BrowserLabel::ACTIVE);
}

TEST_CASE("an unknown setting from the browser is rejected") {
    CHECK(
        errorOf(link::parseFromBrowser(
            R"({"v":2,"type":"browserRequest","seq":1,"autoZoom":"max","label":null,"hold":null,"load":null,"save":null})")) ==
        ParseError::Schema);
}

TEST_CASE("a browser message that isn't an object is rejected") {
    CHECK(errorOf(link::parseFromBrowser("[]")) == ParseError::Schema);
}
