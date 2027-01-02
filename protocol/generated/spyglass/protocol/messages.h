// To read and write JSON, add nlohmann/json:
//
//   Intent intent = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(intent).dump();
//   XplaneState xplaneState = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(xplaneState).dump();
//   XplaneNearby xplaneNearby = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(xplaneNearby).dump();
//   XplaneLabels xplaneLabels = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(xplaneLabels).dump();
//   SavedViews savedViews = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(savedViews).dump();
//   EsRequest esRequest = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(esRequest).dump();
//   EsStatus esStatus = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(esStatus).dump();
//   BrowserSelection browserSelection = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(browserSelection).dump();
//   BrowserRequest browserRequest = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(browserRequest).dump();
//   BrowserStatus browserStatus = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(browserStatus).dump();
//   DeckRequest deckRequest = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(deckRequest).dump();
//   DeckStatus deckStatus = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(deckStatus).dump();
//   UiRequest uiRequest = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(uiRequest).dump();
//   UiState uiState = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(uiState).dump();
//   UiLog uiLog = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(uiLog).dump();
//   PhoneHello phoneHello = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(phoneHello).dump();
//   PhoneWelcome phoneWelcome = nlohmann::json::parse(text);
//   std::string text = nlohmann::json(phoneWelcome).dump();

#pragma once

#include <optional>
#include <nlohmann/json.hpp>

#include <unordered_map>

#ifndef NLOHMANN_OPT_HELPER
#define NLOHMANN_OPT_HELPER
namespace nlohmann {
    template <typename T>
    struct adl_serializer<std::shared_ptr<T>> {
        static void to_json(json & j, const std::shared_ptr<T> & opt) {
            if (!opt) j = nullptr; else j = *opt;
        }

        static std::shared_ptr<T> from_json(const json & j) {
            if (j.is_null()) return std::shared_ptr<T>(); else return std::make_shared<T>(j.get<T>());
        }
    };
    template <typename T>
    struct adl_serializer<std::optional<T>> {
        static void to_json(json & j, const std::optional<T> & opt) {
            if (!opt) j = nullptr; else j = *opt;
        }

        static std::optional<T> from_json(const json & j) {
            if (j.is_null()) return std::optional<T>(); else return std::make_optional<T>(j.get<T>());
        }
    };
}
#endif

namespace spyglass {
namespace protocol {
    using nlohmann::json;

    #ifndef NLOHMANN_UNTYPED_spyglass_protocol_HELPER
    #define NLOHMANN_UNTYPED_spyglass_protocol_HELPER
    inline json get_untyped(const json & j, const char * property) {
        if (j.find(property) != j.end()) {
            return j.at(property).get<json>();
        }
        return json();
    }

    inline json get_untyped(const json & j, std::string property) {
        return get_untyped(j, property.data());
    }
    #endif

    #ifndef NLOHMANN_OPTIONAL_spyglass_protocol_HELPER
    #define NLOHMANN_OPTIONAL_spyglass_protocol_HELPER
    template <typename T>
    inline std::shared_ptr<T> get_heap_optional(const json & j, const char * property) {
        auto it = j.find(property);
        if (it != j.end() && !it->is_null()) {
            return j.at(property).get<std::shared_ptr<T>>();
        }
        return std::shared_ptr<T>();
    }

    template <typename T>
    inline std::shared_ptr<T> get_heap_optional(const json & j, std::string property) {
        return get_heap_optional<T>(j, property.data());
    }
    template <typename T>
    inline std::optional<T> get_stack_optional(const json & j, const char * property) {
        auto it = j.find(property);
        if (it != j.end() && !it->is_null()) {
            return j.at(property).get<std::optional<T>>();
        }
        return std::optional<T>();
    }

    template <typename T>
    inline std::optional<T> get_stack_optional(const json & j, std::string property) {
        return get_stack_optional<T>(j, property.data());
    }
    #endif

    /**
     * How far to move the followed aircraft on screen, in shares of the view's width (ADR 0012).
     */
    struct Nudge {
        /**
         * To the right; negative is left.
         */
        double rightShare;
        /**
         * Up; negative is down.
         */
        double upShare;
    };

    enum class Others : int { ACTIVE, ALL };

    enum class IntentType : int { INTENT };

    /**
     * A camera view: position (MSL), aim and zoom.
     *
     * Where X-Plane's camera is now, held or not.
     */
    struct View {
        /**
         * Metres above mean sea level.
         */
        double altM;
        double headingDeg;
        double latDeg;
        double lonDeg;
        double pitchDeg;
        /**
         * 1 is normal; 2 magnifies twice.
         */
        double zoom;
    };

    /**
     * App to X-Plane plugin: what the camera should do (ADR 0011 rule 2).
     */
    struct Intent {
        /**
         * Raised each time the user asks for the camera (ADR 0011 rule 3).
         */
        int64_t acquireId;
        /**
         * The share of the view's width the target's wingspan fills, zooming with its distance
         * (issue #33); null for off.
         */
        std::optional<double> autoZoom;
        /**
         * Cut to a new target instead of gliding to it; absent: glide.
         */
        std::optional<bool> cutToTarget;
        /**
         * Whether the plugin should hold the camera.
         */
        bool hold;
        /**
         * How far from the camera, in nautical miles, to look for aircraft in any direction for
         * `xplaneNearby`; absent: don't.
         */
        std::optional<double> nearbyNm;
        /**
         * How far to move the followed aircraft on screen, in shares of the view's width (ADR 0012).
         */
        Nudge nudge;
        /**
         * Which other aircraft near the camera to report, for their labels: those not parked, or
         * all; absent: none (ADR 0015).
         */
        std::optional<Others> others;
        /**
         * The fastest the camera turns to a new target, in degrees a second; absent: the rig's
         * usual speed.
         */
        std::optional<double> panDegPerSecond;
        int64_t seq;
        /**
         * The callsign to aim at; absent: none.
         */
        std::optional<std::string> target;
        IntentType type;
        int64_t v;
        /**
         * Where to hold the camera; absent: X-Plane's view when taken.
         */
        std::optional<View> view;
    };

    /**
     * lost: X-Plane took the camera back for acquireId, and the plugin won't take it again for
     * that id.
     */
    enum class CameraHold : int { FREE, HELD, LOST };

    struct XplaneGaze {
        /**
         * True.
         */
        double headingDeg;
        /**
         * The angle the picture is wide.
         */
        double widthDeg;
    };

    /**
     * Look and zoom key presses since the plugin started, while the camera was held; counts
     * only rise (ADR 0012).
     */
    struct Keys {
        /**
         * Presses of look down.
         */
        int64_t lookDown;
        /**
         * Presses of look left.
         */
        int64_t lookLeft;
        /**
         * Presses of look right.
         */
        int64_t lookRight;
        /**
         * Presses of look up.
         */
        int64_t lookUp;
        /**
         * Presses of zoom in.
         */
        int64_t zoomIn;
        /**
         * Presses of zoom out.
         */
        int64_t zoomOut;
    };

    struct OtherAircraft {
        /**
         * Its ICAO type designator; absent if the sim doesn't give it.
         */
        std::optional<std::string> aircraftType;
        /**
         * Its height above mean sea level.
         */
        double altM;
        std::string callsign;
        /**
         * From the camera.
         */
        double rangeM;
        /**
         * Where it is in the view, as the target's rightShare.
         */
        double rightShare;
        /**
         * Its wingspan; absent if not known.
         */
        std::optional<double> spanM;
        /**
         * Likewise, as upShare.
         */
        double upShare;
    };

    struct OthersReport {
        /**
         * The nearest first.
         */
        std::vector<OtherAircraft> aircraft;
        /**
         * The zoom they were shown at.
         */
        double zoom;
    };

    enum class AircraftPhase : int { STAND, TAXI, DEPARTING, APPROACH, FLYING };

    enum class TargetState : int { TRACKING, NOT_FOUND, BAD_POSITION };

    struct TargetReport {
        /**
         * The aircraft's ICAO type designator; absent if the sim doesn't give it.
         */
        std::optional<std::string> aircraftType;
        /**
         * The aircraft's height above mean sea level, or where it was last found; absent if never
         * found.
         */
        std::optional<double> altM;
        std::string callsign;
        /**
         * Where it is in its flight, as in `nearby`, at any distance. Absent or null if not known.
         */
        std::optional<AircraftPhase> phase;
        /**
         * To the aircraft, or where it was last found; absent if never found.
         */
        std::optional<double> rangeM;
        /**
         * How far right of the middle of the view the aircraft was in the last frame, in shares of
         * the view's width; absent when it was never found, and until the camera has settled on it.
         * It differs from the nudge while a look key moves it (ADR 0015).
         */
        std::optional<double> rightShare;
        /**
         * The aircraft's wingspan; absent if the sim doesn't give it.
         */
        std::optional<double> spanM;
        TargetState state;
        /**
         * How far above the middle, likewise.
         */
        std::optional<double> upShare;
        /**
         * The zoom the camera showed the aircraft at in its last frame; absent before the first.
         * The zoom keys take over from it when auto-zoom is on.
         */
        std::optional<double> zoom;
    };

    enum class XplaneStateType : int { XPLANE_STATE };

    /**
     * X-Plane plugin to app: what the plugin is doing (ADR 0011 rule 5).
     */
    struct XplaneState {
        int64_t acquireId;
        /**
         * The last intent applied; absent before the first.
         */
        std::optional<int64_t> appliedSeq;
        /**
         * lost: X-Plane took the camera back for acquireId, and the plugin won't take it again for
         * that id.
         */
        CameraHold camera;
        /**
         * Whether the plugin can draw the labels in X-Plane's picture, and so takes xplaneLabels;
         * absent, from an older plugin: it can't (ADR 0015 rule 15).
         */
        std::optional<bool> drawsLabels;
        /**
         * Where the held camera looks in this frame, with what it follows, the nudge and any swing
         * in it; absent while it isn't held, and from an older plugin.
         */
        std::optional<XplaneGaze> gaze;
        /**
         * Look and zoom key presses since the plugin started, while the camera was held; counts
         * only rise (ADR 0012).
         */
        Keys keys;
        /**
         * The other aircraft near the camera and in its view, when the intent asks for them and the
         * camera is held; empty while the camera moves to a new target (ADR 0015).
         */
        std::optional<OthersReport> others;
        int64_t seq;
        /**
         * The target the plugin was given; absent: none.
         */
        std::optional<TargetReport> target;
        XplaneStateType type;
        int64_t v;
        /**
         * Where X-Plane's camera is now, held or not.
         */
        View view;
    };

    struct NearbyAircraft {
        /**
         * Its ICAO type designator; absent if the sim doesn't give it.
         */
        std::optional<std::string> aircraftType;
        /**
         * Its height above mean sea level.
         */
        double altM;
        /**
         * Its true bearing from the camera.
         */
        double bearingDeg;
        std::string callsign;
        /**
         * Its true heading; absent if not known.
         */
        std::optional<double> headingDeg;
        /**
         * taxi: on the ground, and has moved in the last 5 minutes. stand: on the ground otherwise.
         * departing: on the ground, faster than 30 kt, and hasn't just landed. approach: coming
         * down below 4,000 ft above the ground, or levelled off since, and until it slows down once
         * landed. flying: any other in the air. Absent or null if its height isn't known.
         */
        std::optional<AircraftPhase> phase;
        /**
         * From the camera.
         */
        double rangeM;
    };

    enum class XplaneNearbyType : int { XPLANE_NEARBY };

    /**
     * X-Plane plugin to app: the aircraft near the camera in any direction, about once a second
     * while the intent asks for them and the camera is held (ADR 0021 rule 8, ADR 0022). On its
     * own, as `xplaneState` has no room for this many.
     */
    struct XplaneNearby {
        /**
         * The nearest first, and those on stand after the others. Where there are too many, the
         * last are left out.
         */
        std::vector<NearbyAircraft> aircraft;
        XplaneNearbyType type;
        int64_t v;
    };

    /**
     * What a label says of an aircraft's flight, beyond what X-Plane knows. Empty where not
     * known.
     */
    struct LabelFlight {
        /**
         * The ICAO type designator in its flight plan.
         */
        std::string aircraftType;
        std::string callsign;
        /**
         * The ICAO code of the airport it flies to.
         */
        std::string destination;
        /**
         * The ICAO designator of the airline operating the flight, for when neither is known.
         */
        std::string operatorCode;
        /**
         * The ICAO code of the airport it left.
         */
        std::string origin;
        /**
         * What the pilot says on the radio, for an airline that isn't known.
         */
        std::string radioCallsign;
        /**
         * The wake turbulence category.
         */
        std::string wake;
    };

    enum class LabelStyle : int { CARD, RADAR };

    enum class XplaneLabelsType : int { XPLANE_LABELS };

    /**
     * App to X-Plane plugin: the labels to draw while the camera is held (ADR 0015 rule 15).
     * Only for a plugin whose xplaneState says it drawsLabels.
     */
    struct XplaneLabels {
        /**
         * The flights of the aircraft with a label. One that isn't here has a label with what
         * X-Plane knows.
         */
        std::vector<LabelFlight> flights;
        /**
         * Whether they are dark.
         */
        bool night;
        int64_t seq;
        /**
         * How they look; absent: no labels. Which aircraft have one is up to the intent's target
         * and others.
         */
        std::optional<LabelStyle> style;
        XplaneLabelsType type;
        int64_t v;
    };

    struct NamedView {
        std::string name;
        View view;
    };

    struct AirportViews {
        /**
         * The view marked as the airport's default; absent or null, the first is.
         */
        std::optional<std::string> defaultView;
        std::string icao;
        /**
         * In the order first saved.
         */
        std::vector<NamedView> views;
    };

    /**
     * What the app keeps between runs: named camera views by airport (issue #44), how the
     * camera goes to a new target, how far away it follows one, and how long it stays with one
     * that transmitted.
     */
    struct SavedViews {
        std::vector<AirportViews> airports;
        /**
         * Whether the camera swings to a new target; absent: it does.
         */
        std::optional<bool> cinematic;
        /**
         * The fastest it swings there, in degrees a second; absent: the usual speed.
         */
        std::optional<double> panDegPerSecond;
        /**
         * How far away a target can be and still be followed, in nautical miles; absent: the usual
         * 5.
         */
        std::optional<double> rangeNm;
        /**
         * The shortest time the camera stays with an aircraft that transmitted; absent: the usual 4.
         */
        std::optional<double> voiceStaySeconds;
    };

    struct EsFlight {
        /**
         * ICAO type designator.
         */
        std::optional<std::string> aircraftType;
        /**
         * The aircraft, as in esStatus's following.
         */
        std::string callsign;
        /**
         * ICAO code of the arrival airport.
         */
        std::optional<std::string> destination;
        /**
         * ICAO code of the departure airport.
         */
        std::optional<std::string> origin;
        /**
         * ICAO wake turbulence category.
         */
        std::optional<std::string> wake;
    };

    /**
     * The auto-zoom in use. `on` is the wide one, by the name it had up to 0.2.1, so that older
     * plugins and extensions can read it.
     */
    enum class EsAutoZoom : int { OFF, ON, SPOTTER };

    enum class EsRequestKind : int { ACQUIRE, RELEASE, NONE, TRACK, RANGE, UI, AUTOZOOM, CINEMATIC, VOICE, POSITION, POSITION_SAVE, POSITION_LOAD, POSITION_LIST, POSITION_DEFAULT, POSITION_RENAME, POSITION_DELETE, LABEL, RESET, STATUS };

    enum class EsLabel : int { OFF, ON, ACTIVE, ALL, AUTO, DAY, NIGHT, CARD, RADAR };

    struct EsCommand {
        /**
         * Metres above mean sea level for position; null keeps the current altitude, and it is null
         * for any other kind.
         */
        std::optional<double> altM;
        /**
         * How auto-zoom frames the target (`on` is wide): given for autozoom, and only for autozoom.
         */
        std::optional<EsAutoZoom> autoZoom;
        /**
         * The aircraft to track: given for track, and only for track.
         */
        std::optional<std::string> callsign;
        /**
         * Whether the camera swings to a new target, or cuts to it: given for cinematic, and only
         * for cinematic.
         */
        std::optional<bool> cinematic;
        /**
         * The airport of a saved view: may be given for acquire and the position kinds that name a
         * view, and positionList; null leaves it to the airport in context (issue #44).
         */
        std::optional<std::string> icao;
        EsRequestKind kind;
        /**
         * Which aircraft to label (on is the one followed, active also the others that aren't
         * parked), how the labels look: by the light in the sim, or always for day or night; or
         * their style: the card, or a controller's radar label. Given for label, and only for label.
         */
        std::optional<EsLabel> label;
        /**
         * Degrees north to move the camera to: given for position, and only for position.
         */
        std::optional<double> latDeg;
        /**
         * Degrees east to move the camera to: given for position, and only for position.
         */
        std::optional<double> lonDeg;
        /**
         * The name to give the view: given for positionRename, and only for positionRename.
         */
        std::optional<std::string> newName;
        /**
         * The fastest the camera swings to a new target, in degrees a second: may be given for
         * cinematic, and only for cinematic; null leaves it as it is.
         */
        std::optional<double> panDegPerSecond;
        /**
         * How far away an aircraft can be and still be followed, in nautical miles: given for
         * range, and only for range.
         */
        std::optional<double> rangeNm;
        /**
         * Whether Spyglass's window is to be open: given for ui, and only for ui.
         */
        std::optional<bool> ui;
        /**
         * A saved view's name: given for positionSave, positionLoad, positionDefault,
         * positionRename (the one to rename) and positionDelete, may be for acquire, and is null
         * for any other kind.
         */
        std::optional<std::string> view;
        /**
         * Whether the camera follows whichever aircraft is transmitting: given for voice, and only
         * for voice.
         */
        std::optional<bool> voice;
        /**
         * The shortest time the camera stays with an aircraft that transmitted: may be given for
         * voice, and only for voice; null leaves it as it is.
         */
        std::optional<double> voiceStaySeconds;
    };

    enum class EsRequestType : int { ES_REQUEST };

    /**
     * EuroScope plugin to app: the user's latest request, until the app answers it (ADR 0013
     * rule 2).
     */
    struct EsRequest {
        /**
         * The flight plan of the aircraft the app says it follows, for its label (ADR 0015);
         * absent: none known.
         */
        std::optional<EsFlight> flight;
        /**
         * The Windows process id of the plugin's EuroScope, so a Spyglass that EuroScope started
         * closes once the last one has (ADR 0013 rule 9).
         */
        std::optional<int64_t> processId;
        /**
         * The request requestId names; absent once the app has answered it, or before the first.
         */
        std::optional<EsCommand> request;
        /**
         * Raised for each request; the first is above the plugin's load time in ms since the epoch,
         * so ids are new across reloads.
         */
        int64_t requestId;
        int64_t seq;
        /**
         * The aircraft whose transmissions the user hears now, as the voice client tells the RDF
         * plugin in this EuroScope (ADR 0023 rule 9); absent or null: RDF isn't loaded.
         */
        std::optional<std::vector<std::string>> transmitting;
        EsRequestType type;
        int64_t v;
    };

    struct EsCamera {
        /**
         * The view's heading when it follows no aircraft; following one, it faces the aircraft.
         */
        double headingDeg;
        double latDeg;
        double lonDeg;
    };

    enum class EsStatusType : int { ES_STATUS };

    struct EsSavedView {
        /**
         * The held camera is at this view.
         */
        bool active;
        double headingDeg;
        std::string icao;
        double latDeg;
        double lonDeg;
        std::string name;
    };

    /**
     * App to EuroScope plugin: answers, notices and the aircraft followed (ADR 0013 rules 4 and
     * 5).
     */
    struct EsStatus {
        /**
         * The last requestId the app carried out; 0 before the first.
         */
        int64_t answeredId;
        /**
         * The held camera, for the plugin to draw on the radar screen: where it is and the way its
         * view faces. Absent or null while the camera isn't held.
         */
        std::optional<EsCamera> camera;
        /**
         * The aircraft the camera follows; absent: none. Ctrl+click on it means none (issue #36).
         */
        std::optional<std::string> following;
        /**
         * The lines messageId names, to show in EuroScope once: answers to the plugin's requests
         * and the app's notices.
         */
        std::vector<std::string> lines;
        /**
         * Changes with each new set of lines; the first is above the app's start time in ms since
         * the epoch, so ids are new across restarts.
         */
        int64_t messageId;
        int64_t seq;
        EsStatusType type;
        int64_t v;
        /**
         * The saved views nearest the camera (issue #44), nearest first, for the plugin to draw
         * with their names. Absent or null: none near.
         */
        std::optional<std::vector<EsSavedView>> views;
    };

    /**
     * broken: an aircraft's panel is open but its callsign can't be read, so callsign means
     * nothing.
     */
    enum class BrowserReader : int { OK, BROKEN };

    enum class BrowserSelectionType : int { BROWSER_SELECTION };

    /**
     * Browser extension to app: the aircraft selected on a supported website, or none while
     * following is switched off (ADR 0014 rule 3).
     */
    struct BrowserSelection {
        /**
         * The aircraft selected, or null for none.
         */
        std::optional<std::string> callsign;
        /**
         * broken: an aircraft's panel is open but its callsign can't be read, so callsign means
         * nothing.
         */
        BrowserReader reader;
        int64_t seq;
        /**
         * The website's name in the extension's settings, to show the user; null before any site
         * was read.
         */
        std::optional<std::string> site;
        BrowserSelectionType type;
        int64_t v;
    };

    /**
     * Which aircraft have a label (ADR 0015).
     */
    enum class BrowserLabel : int { OFF, ON, ACTIVE, ALL };

    /**
     * A saved view's airport and name (issue #44), as the browser extension's menu names it.
     */
    struct BrowserView {
        std::string icao;
        std::string name;
    };

    enum class BrowserRequestType : int { BROWSER_REQUEST };

    /**
     * Browser extension to app: what the user chose in its menu, sent once; the parts not
     * chosen are null (ADR 0014 rule 11).
     */
    struct BrowserRequest {
        /**
         * The auto-zoom to use, or null to leave it. `on` is the wide one.
         */
        std::optional<EsAutoZoom> autoZoom;
        /**
         * true to take the sim's camera, false to give it back.
         */
        std::optional<bool> hold;
        /**
         * Which aircraft to label, or null to leave it.
         */
        std::optional<BrowserLabel> label;
        /**
         * The saved view to move the camera to.
         */
        std::optional<BrowserView> load;
        /**
         * The name to save the camera's view under, over any saved there before.
         */
        std::optional<BrowserView> save;
        int64_t seq;
        BrowserRequestType type;
        int64_t v;
    };

    /**
     * Whether Spyglass holds the sim's camera, or is asking for it.
     */
    enum class BrowserCamera : int { FREE, ASKING, HELD };

    struct BrowserCameraAt {
        /**
         * The aircraft the camera follows, whoever chose it.
         */
        std::optional<std::string> following;
        /**
         * The view's heading when it follows no aircraft; following one, it faces the aircraft.
         */
        double headingDeg;
        double latDeg;
        double lonDeg;
    };

    enum class BrowserStatusType : int { BROWSER_STATUS };

    struct BrowserSavedView {
        double headingDeg;
        std::string icao;
        double latDeg;
        double lonDeg;
        std::string name;
    };

    /**
     * App to browser extension: whether the camera follows the browser's aircraft, and the
     * settings its menu shows (ADR 0014 rule 3).
     */
    struct BrowserStatus {
        /**
         * The airport in context, offered for saving a view.
         */
        std::optional<std::string> airport;
        /**
         * What Spyglass said to the menu's last request, for a few seconds.
         */
        std::optional<std::string> answer;
        /**
         * The saved view the held camera is at, or null.
         */
        std::optional<BrowserView> at;
        /**
         * The auto-zoom in use. `on` is the wide one, by the name it had up to 0.2.1, so that older
         * plugins and extensions can read it.
         */
        EsAutoZoom autoZoom;
        /**
         * Whether Spyglass holds the sim's camera, or is asking for it.
         */
        BrowserCamera camera;
        /**
         * The held camera, for the extension to draw on the website's map; null while it isn't held.
         */
        std::optional<BrowserCameraAt> cameraAt;
        /**
         * Which aircraft have a label (ADR 0015).
         */
        BrowserLabel label;
        /**
         * Why only the followed aircraft has a label though more were asked for, or null.
         */
        std::optional<std::string> labelNote;
        /**
         * Why the camera isn't following the browser's aircraft, to show the user; null while it is.
         */
        std::optional<std::string> reason;
        int64_t seq;
        /**
         * The browser's aircraft while the camera follows it, otherwise null.
         */
        std::optional<std::string> tracking;
        BrowserStatusType type;
        int64_t v;
        /**
         * The saved views, those of the airport in context first (issue #44).
         */
        std::vector<BrowserSavedView> views;
    };

    struct DeckPress {
        /**
         * Presses of look right; negative is left.
         */
        int64_t lookRight;
        /**
         * Presses of look up; negative is down.
         */
        int64_t lookUp;
        /**
         * Presses of zoom in; negative is out.
         */
        int64_t zoomIn;
    };

    enum class DeckRequestType : int { DECK_REQUEST };

    /**
     * Stream Deck plugin to app: what the user pressed, sent once, or neither as the heartbeat
     * (ADR 0022).
     */
    struct DeckRequest {
        /**
         * A console command, but quit.
         */
        std::optional<std::string> command;
        /**
         * Whether a key or dial shows the aircraft near the camera, so the sim is to be asked for
         * them.
         */
        bool nearby;
        /**
         * Presses of the look and zoom keys, as in the sim (ADR 0012).
         */
        std::optional<DeckPress> press;
        int64_t seq;
        DeckRequestType type;
        int64_t v;
    };

    struct DeckFollowing {
        /**
         * Its ICAO type designator, or null if not known.
         */
        std::optional<std::string> aircraftType;
        std::string callsign;
        /**
         * From the camera, or null until the sim finds it.
         */
        std::optional<double> distanceNm;
        /**
         * Whether the camera is on it now.
         */
        bool found;
        /**
         * Where it is in its flight, as in `nearby`, at any distance. Absent or null if not known.
         */
        std::optional<AircraftPhase> phase;
    };

    enum class DeckLabelLook : int { AUTO, DAY, NIGHT };

    struct DeckAircraft {
        /**
         * Its ICAO type designator, or null if not known.
         */
        std::optional<std::string> aircraftType;
        std::string callsign;
        double distanceNm;
        /**
         * Its true heading, or null if not known.
         */
        std::optional<double> headingDeg;
        /**
         * taxi: on the ground, and has moved in the last 5 minutes. stand: on the ground otherwise.
         * departing: on the ground, faster than 30 kt, and hasn't just landed. approach: coming
         * down below 4,000 ft above the ground, or levelled off since, and until it slows down once
         * landed. flying: any other in the air. Absent or null if its height isn't known.
         */
        std::optional<AircraftPhase> phase;
    };

    enum class DeckStatusType : int { DECK_STATUS };

    struct DeckView {
        double headingDeg;
        std::string icao;
        std::string name;
    };

    /**
     * App to Stream Deck plugin: everything its keys show (ADR 0022).
     */
    struct DeckStatus {
        /**
         * The airport the camera is at, or null if that isn't known: the keys offer its views, and
         * save there.
         */
        std::optional<std::string> airport;
        /**
         * The saved view the held camera is at, or null.
         */
        std::optional<BrowserView> at;
        EsAutoZoom autoZoom;
        /**
         * Whether Spyglass holds the sim's camera, or is asking for it.
         */
        BrowserCamera camera;
        /**
         * Whether the camera swings to a new aircraft, instead of jumping.
         */
        bool cinematic;
        /**
         * The aircraft Spyglass is told to follow, or null.
         */
        std::optional<DeckFollowing> following;
        BrowserLabel label;
        DeckLabelLook labelLook;
        LabelStyle labelStyle;
        /**
         * Whether the look keys moved the aircraft off the centre.
         */
        bool moved;
        /**
         * The aircraft near the held camera, in any direction, the nearest first, and those on
         * stand after the others. Empty unless asked for.
         */
        std::vector<DeckAircraft> nearby;
        int64_t seq;
        /**
         * Whether a sim is connected.
         */
        bool sim;
        DeckStatusType type;
        int64_t v;
        /**
         * The saved views, of every airport.
         */
        std::vector<DeckView> views;
        /**
         * The zoom the camera shows, to 0.1, or null until it is held.
         */
        std::optional<double> zoom;
    };

    /**
     * The map (ADR 0021 rule 8).
     */
    struct UiNewMap {
        /**
         * The one picked: one of `rangesNm`.
         */
        double rangeNm;
        /**
         * The ranges to pick from, the shortest first, no two alike.
         */
        std::vector<double> rangesNm;
        bool shown;
    };

    struct UiPress {
        /**
         * Presses of look right; negative is left.
         */
        int64_t lookRight;
        /**
         * Presses of look up; negative is down.
         */
        int64_t lookUp;
        /**
         * Presses of zoom in; negative is out.
         */
        int64_t zoomIn;
    };

    /**
     * The window's colours (ADR 0021 rule 11); system: as the computer is set.
     */
    enum class UiTheme : int { SYSTEM, LIGHT, DARK };

    enum class UiRequestType : int { UI_REQUEST };

    /**
     * Window to app: one choice the user made there (ADR 0021 rule 4).
     */
    struct UiRequest {
        /**
         * A console command.
         */
        std::optional<std::string> command;
        /**
         * For its answer to name: one more than the last, from 1 in the window and from anywhere on
         * a phone.
         */
        int64_t id;
        /**
         * How the map is to be, all of it; null: as it is.
         */
        std::optional<UiNewMap> map;
        /**
         * Presses of the look and zoom keys, as in the sim (ADR 0012).
         */
        std::optional<UiPress> press;
        /**
         * The window's colours (ADR 0021 rule 11); system: as the computer is set; null: as they
         * are.
         */
        std::optional<UiTheme> theme;
        UiRequestType type;
        int64_t v;
    };

    struct UiAnswer {
        /**
         * The request's id.
         */
        int64_t id;
        /**
         * What the terminal shows for it at once; none while the sim is still to confirm it. That
         * line comes in the log.
         */
        std::vector<std::string> lines;
    };

    struct UiCameraAt {
        /**
         * Where it looks now, to 1 degree, whatever it follows.
         */
        double headingDeg;
        double latDeg;
        double lonDeg;
        /**
         * The angle its picture is wide, to 0.5 degrees: smaller when zoomed in.
         */
        double widthDeg;
    };

    struct UiFollowing {
        /**
         * Its ICAO type designator, or null if not known.
         */
        std::optional<std::string> aircraftType;
        /**
         * Its height above mean sea level in feet, to 100, or null if not known.
         */
        std::optional<int64_t> altitudeFt;
        std::string callsign;
        /**
         * Where it flies to.
         */
        std::optional<std::string> destination;
        /**
         * From the camera, or null until the sim finds it.
         */
        std::optional<double> distanceNm;
        /**
         * Whether the camera is on it now.
         */
        bool found;
        /**
         * Where it flies from, an ICAO code, or null if not known.
         */
        std::optional<std::string> origin;
        /**
         * Where it is in its flight, as in `nearby`, at any distance. Absent or null if not known.
         */
        std::optional<AircraftPhase> phase;
    };

    /**
     * The map (ADR 0021 rule 8).
     */
    struct UiMap {
        /**
         * The one picked: one of `rangesNm`.
         */
        double rangeNm;
        /**
         * The ranges to pick from, the shortest first, no two alike.
         */
        std::vector<double> rangesNm;
        bool shown;
    };

    struct UiAircraft {
        /**
         * Its ICAO type designator, or null if not known.
         */
        std::optional<std::string> aircraftType;
        /**
         * Its height above mean sea level in feet, to 100, or null if not known.
         */
        std::optional<int64_t> altitudeFt;
        /**
         * Its true bearing from the camera.
         */
        double bearingDeg;
        std::string callsign;
        /**
         * Where it flies to.
         */
        std::optional<std::string> destination;
        double distanceNm;
        /**
         * Its true heading, or null if not known.
         */
        std::optional<double> headingDeg;
        /**
         * Where it flies from, an ICAO code, or null if not known.
         */
        std::optional<std::string> origin;
        /**
         * taxi: on the ground, and has moved in the last 5 minutes. stand: on the ground otherwise.
         * departing: on the ground, faster than 30 kt, and hasn't just landed. approach: coming
         * down below 4,000 ft above the ground, or levelled off since, and until it slows down once
         * landed. flying: any other in the air. Absent or null if its height isn't known.
         */
        std::optional<AircraftPhase> phase;
    };

    struct UiPhone {
        /**
         * What to open on one; null: this PC is on no home network.
         */
        std::optional<std::string> address;
        /**
         * The six digits to type there, while a code works.
         */
        std::optional<std::string> code;
        int64_t connected;
        /**
         * Why it can't listen.
         */
        std::optional<std::string> failure;
        /**
         * Whether Spyglass listens for them.
         */
        bool on;
        int64_t paired;
    };

    enum class UiSim : int { MSFS, XPLANE };

    enum class UiStateType : int { UI_STATE };

    struct UiView {
        double headingDeg;
        std::string icao;
        /**
         * Whether it is its airport's default view.
         */
        bool isDefault;
        double latDeg;
        double lonDeg;
        std::string name;
    };

    /**
     * App to its window: everything the window shows but the log (ADR 0021 rule 4).
     */
    struct UiState {
        /**
         * The airport the camera is at, or null if that isn't known.
         */
        std::optional<std::string> airport;
        /**
         * The last request answered, or null before any.
         */
        std::optional<UiAnswer> answer;
        /**
         * The saved view the held camera is at, or null.
         */
        std::optional<BrowserView> at;
        EsAutoZoom autoZoom;
        /**
         * Whether Spyglass holds the sim's camera, or is asking for it.
         */
        BrowserCamera camera;
        /**
         * The held camera, for the map; null while it isn't held.
         */
        std::optional<UiCameraAt> cameraAt;
        /**
         * Whether the camera swings to a new aircraft, instead of jumping.
         */
        bool cinematic;
        /**
         * Whether EuroScope is connected.
         */
        bool euroScope;
        /**
         * The aircraft Spyglass is told to follow, or null.
         */
        std::optional<UiFollowing> following;
        BrowserLabel label;
        DeckLabelLook labelLook;
        /**
         * Why only the followed aircraft has a label though more were asked for, or null.
         */
        std::optional<std::string> labelNote;
        LabelStyle labelStyle;
        /**
         * Why the sim took the camera back, as in `you changed view in MSFS`, until it is taken
         * again; null otherwise.
         */
        std::optional<std::string> lost;
        /**
         * The map (ADR 0021 rule 8).
         */
        UiMap map;
        /**
         * Whether the look keys moved the aircraft off the centre.
         */
        bool moved;
        /**
         * The aircraft near the held camera, in any direction, the nearest first, and those on
         * stand after the others.
         */
        std::vector<UiAircraft> nearby;
        /**
         * The fastest it swings there.
         */
        double panDegPerSecond;
        /**
         * Phones and tablets (ADR 0024); null on one of them.
         */
        std::optional<UiPhone> phone;
        /**
         * How far from the camera an aircraft can be followed.
         */
        double rangeNm;
        int64_t seq;
        /**
         * The sim connected, or null.
         */
        std::optional<UiSim> sim;
        /**
         * The window's colours (ADR 0021 rule 11); system: as the computer is set.
         */
        UiTheme theme;
        UiStateType type;
        int64_t v;
        /**
         * The saved views, those of the airport in context first.
         */
        std::vector<UiView> views;
        /**
         * The zoom the camera shows, to 0.1, or null until it is held.
         */
        std::optional<double> zoom;
    };

    struct UiLogLine {
        /**
         * When, in milliseconds since 1970 in UTC.
         */
        int64_t at;
        std::string text;
    };

    enum class UiLogType : int { UI_LOG };

    /**
     * App to its window: lines the terminal showed (ADR 0021 rule 4).
     */
    struct UiLog {
        /**
         * Whether the page is to start its log again with these, as it has just loaded.
         */
        bool fresh;
        std::vector<UiLogLine> lines;
        UiLogType type;
        int64_t v;
    };

    enum class PhoneHelloType : int { PHONE_HELLO };

    /**
     * Phone or tablet to app: its first message, with one of the two (ADR 0024 rule 7).
     */
    struct PhoneHello {
        /**
         * The code that Spyglass shows on the PC.
         */
        std::optional<std::string> code;
        /**
         * The key it was given when it was paired.
         */
        std::optional<std::string> key;
        PhoneHelloType type;
        int64_t v;
    };

    enum class PhoneWelcomeType : int { PHONE_WELCOME };

    /**
     * App to phone or tablet: the answer to its phoneHello. After a refusal the connection
     * closes.
     */
    struct PhoneWelcome {
        /**
         * The key it has from now on; null when it had one, or was refused.
         */
        std::optional<std::string> key;
        /**
         * Why it was refused, to show the user; null: it wasn't.
         */
        std::optional<std::string> refused;
        /**
         * Names this run of Spyglass: a page that met another has to load itself again.
         */
        std::string run;
        PhoneWelcomeType type;
        int64_t v;
    };
}
}

namespace spyglass {
namespace protocol {
    void from_json(const json & j, Nudge & x);
    void to_json(json & j, const Nudge & x);

    void from_json(const json & j, View & x);
    void to_json(json & j, const View & x);

    void from_json(const json & j, Intent & x);
    void to_json(json & j, const Intent & x);

    void from_json(const json & j, XplaneGaze & x);
    void to_json(json & j, const XplaneGaze & x);

    void from_json(const json & j, Keys & x);
    void to_json(json & j, const Keys & x);

    void from_json(const json & j, OtherAircraft & x);
    void to_json(json & j, const OtherAircraft & x);

    void from_json(const json & j, OthersReport & x);
    void to_json(json & j, const OthersReport & x);

    void from_json(const json & j, TargetReport & x);
    void to_json(json & j, const TargetReport & x);

    void from_json(const json & j, XplaneState & x);
    void to_json(json & j, const XplaneState & x);

    void from_json(const json & j, NearbyAircraft & x);
    void to_json(json & j, const NearbyAircraft & x);

    void from_json(const json & j, XplaneNearby & x);
    void to_json(json & j, const XplaneNearby & x);

    void from_json(const json & j, LabelFlight & x);
    void to_json(json & j, const LabelFlight & x);

    void from_json(const json & j, XplaneLabels & x);
    void to_json(json & j, const XplaneLabels & x);

    void from_json(const json & j, NamedView & x);
    void to_json(json & j, const NamedView & x);

    void from_json(const json & j, AirportViews & x);
    void to_json(json & j, const AirportViews & x);

    void from_json(const json & j, SavedViews & x);
    void to_json(json & j, const SavedViews & x);

    void from_json(const json & j, EsFlight & x);
    void to_json(json & j, const EsFlight & x);

    void from_json(const json & j, EsCommand & x);
    void to_json(json & j, const EsCommand & x);

    void from_json(const json & j, EsRequest & x);
    void to_json(json & j, const EsRequest & x);

    void from_json(const json & j, EsCamera & x);
    void to_json(json & j, const EsCamera & x);

    void from_json(const json & j, EsSavedView & x);
    void to_json(json & j, const EsSavedView & x);

    void from_json(const json & j, EsStatus & x);
    void to_json(json & j, const EsStatus & x);

    void from_json(const json & j, BrowserSelection & x);
    void to_json(json & j, const BrowserSelection & x);

    void from_json(const json & j, BrowserView & x);
    void to_json(json & j, const BrowserView & x);

    void from_json(const json & j, BrowserRequest & x);
    void to_json(json & j, const BrowserRequest & x);

    void from_json(const json & j, BrowserCameraAt & x);
    void to_json(json & j, const BrowserCameraAt & x);

    void from_json(const json & j, BrowserSavedView & x);
    void to_json(json & j, const BrowserSavedView & x);

    void from_json(const json & j, BrowserStatus & x);
    void to_json(json & j, const BrowserStatus & x);

    void from_json(const json & j, DeckPress & x);
    void to_json(json & j, const DeckPress & x);

    void from_json(const json & j, DeckRequest & x);
    void to_json(json & j, const DeckRequest & x);

    void from_json(const json & j, DeckFollowing & x);
    void to_json(json & j, const DeckFollowing & x);

    void from_json(const json & j, DeckAircraft & x);
    void to_json(json & j, const DeckAircraft & x);

    void from_json(const json & j, DeckView & x);
    void to_json(json & j, const DeckView & x);

    void from_json(const json & j, DeckStatus & x);
    void to_json(json & j, const DeckStatus & x);

    void from_json(const json & j, UiNewMap & x);
    void to_json(json & j, const UiNewMap & x);

    void from_json(const json & j, UiPress & x);
    void to_json(json & j, const UiPress & x);

    void from_json(const json & j, UiRequest & x);
    void to_json(json & j, const UiRequest & x);

    void from_json(const json & j, UiAnswer & x);
    void to_json(json & j, const UiAnswer & x);

    void from_json(const json & j, UiCameraAt & x);
    void to_json(json & j, const UiCameraAt & x);

    void from_json(const json & j, UiFollowing & x);
    void to_json(json & j, const UiFollowing & x);

    void from_json(const json & j, UiMap & x);
    void to_json(json & j, const UiMap & x);

    void from_json(const json & j, UiAircraft & x);
    void to_json(json & j, const UiAircraft & x);

    void from_json(const json & j, UiPhone & x);
    void to_json(json & j, const UiPhone & x);

    void from_json(const json & j, UiView & x);
    void to_json(json & j, const UiView & x);

    void from_json(const json & j, UiState & x);
    void to_json(json & j, const UiState & x);

    void from_json(const json & j, UiLogLine & x);
    void to_json(json & j, const UiLogLine & x);

    void from_json(const json & j, UiLog & x);
    void to_json(json & j, const UiLog & x);

    void from_json(const json & j, PhoneHello & x);
    void to_json(json & j, const PhoneHello & x);

    void from_json(const json & j, PhoneWelcome & x);
    void to_json(json & j, const PhoneWelcome & x);

    void from_json(const json & j, Others & x);
    void to_json(json & j, const Others & x);

    void from_json(const json & j, IntentType & x);
    void to_json(json & j, const IntentType & x);

    void from_json(const json & j, CameraHold & x);
    void to_json(json & j, const CameraHold & x);

    void from_json(const json & j, AircraftPhase & x);
    void to_json(json & j, const AircraftPhase & x);

    void from_json(const json & j, TargetState & x);
    void to_json(json & j, const TargetState & x);

    void from_json(const json & j, XplaneStateType & x);
    void to_json(json & j, const XplaneStateType & x);

    void from_json(const json & j, XplaneNearbyType & x);
    void to_json(json & j, const XplaneNearbyType & x);

    void from_json(const json & j, LabelStyle & x);
    void to_json(json & j, const LabelStyle & x);

    void from_json(const json & j, XplaneLabelsType & x);
    void to_json(json & j, const XplaneLabelsType & x);

    void from_json(const json & j, EsAutoZoom & x);
    void to_json(json & j, const EsAutoZoom & x);

    void from_json(const json & j, EsRequestKind & x);
    void to_json(json & j, const EsRequestKind & x);

    void from_json(const json & j, EsLabel & x);
    void to_json(json & j, const EsLabel & x);

    void from_json(const json & j, EsRequestType & x);
    void to_json(json & j, const EsRequestType & x);

    void from_json(const json & j, EsStatusType & x);
    void to_json(json & j, const EsStatusType & x);

    void from_json(const json & j, BrowserReader & x);
    void to_json(json & j, const BrowserReader & x);

    void from_json(const json & j, BrowserSelectionType & x);
    void to_json(json & j, const BrowserSelectionType & x);

    void from_json(const json & j, BrowserLabel & x);
    void to_json(json & j, const BrowserLabel & x);

    void from_json(const json & j, BrowserRequestType & x);
    void to_json(json & j, const BrowserRequestType & x);

    void from_json(const json & j, BrowserCamera & x);
    void to_json(json & j, const BrowserCamera & x);

    void from_json(const json & j, BrowserStatusType & x);
    void to_json(json & j, const BrowserStatusType & x);

    void from_json(const json & j, DeckRequestType & x);
    void to_json(json & j, const DeckRequestType & x);

    void from_json(const json & j, DeckLabelLook & x);
    void to_json(json & j, const DeckLabelLook & x);

    void from_json(const json & j, DeckStatusType & x);
    void to_json(json & j, const DeckStatusType & x);

    void from_json(const json & j, UiTheme & x);
    void to_json(json & j, const UiTheme & x);

    void from_json(const json & j, UiRequestType & x);
    void to_json(json & j, const UiRequestType & x);

    void from_json(const json & j, UiSim & x);
    void to_json(json & j, const UiSim & x);

    void from_json(const json & j, UiStateType & x);
    void to_json(json & j, const UiStateType & x);

    void from_json(const json & j, UiLogType & x);
    void to_json(json & j, const UiLogType & x);

    void from_json(const json & j, PhoneHelloType & x);
    void to_json(json & j, const PhoneHelloType & x);

    void from_json(const json & j, PhoneWelcomeType & x);
    void to_json(json & j, const PhoneWelcomeType & x);

    inline void from_json(const json & j, Nudge& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.rightShare = j.at("rightShare").get<double>();
        x.upShare = j.at("upShare").get<double>();
    }

    inline void to_json(json & j, const Nudge & x) {
        j = json::object();
        j["rightShare"] = x.rightShare;
        j["upShare"] = x.upShare;
    }

    inline void from_json(const json & j, View& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.altM = j.at("altM").get<double>();
        x.headingDeg = j.at("headingDeg").get<double>();
        x.latDeg = j.at("latDeg").get<double>();
        x.lonDeg = j.at("lonDeg").get<double>();
        x.pitchDeg = j.at("pitchDeg").get<double>();
        x.zoom = j.at("zoom").get<double>();
    }

    inline void to_json(json & j, const View & x) {
        j = json::object();
        j["altM"] = x.altM;
        j["headingDeg"] = x.headingDeg;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
        j["pitchDeg"] = x.pitchDeg;
        j["zoom"] = x.zoom;
    }

    inline void from_json(const json & j, Intent& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("acquireId") != j.end() && !j.at("acquireId").is_number_integer()) throw std::runtime_error("Expected integer");
        x.acquireId = j.at("acquireId").get<int64_t>();
        j.at("autoZoom");
        x.autoZoom = get_stack_optional<double>(j, "autoZoom");
        x.cutToTarget = get_stack_optional<bool>(j, "cutToTarget");
        x.hold = j.at("hold").get<bool>();
        x.nearbyNm = get_stack_optional<double>(j, "nearbyNm");
        x.nudge = j.at("nudge").get<Nudge>();
        x.others = get_stack_optional<Others>(j, "others");
        x.panDegPerSecond = get_stack_optional<double>(j, "panDegPerSecond");
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.target = get_stack_optional<std::string>(j, "target");
        x.type = j.at("type").get<IntentType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
        x.view = get_stack_optional<View>(j, "view");
    }

    inline void to_json(json & j, const Intent & x) {
        j = json::object();
        j["acquireId"] = x.acquireId;
        j["autoZoom"] = x.autoZoom;
        j["cutToTarget"] = x.cutToTarget;
        j["hold"] = x.hold;
        j["nearbyNm"] = x.nearbyNm;
        j["nudge"] = x.nudge;
        j["others"] = x.others;
        j["panDegPerSecond"] = x.panDegPerSecond;
        j["seq"] = x.seq;
        j["target"] = x.target;
        j["type"] = x.type;
        j["v"] = x.v;
        j["view"] = x.view;
    }

    inline void from_json(const json & j, XplaneGaze& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.headingDeg = j.at("headingDeg").get<double>();
        x.widthDeg = j.at("widthDeg").get<double>();
    }

    inline void to_json(json & j, const XplaneGaze & x) {
        j = json::object();
        j["headingDeg"] = x.headingDeg;
        j["widthDeg"] = x.widthDeg;
    }

    inline void from_json(const json & j, Keys& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("lookDown") != j.end() && !j.at("lookDown").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookDown = j.at("lookDown").get<int64_t>();
        if (j.find("lookLeft") != j.end() && !j.at("lookLeft").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookLeft = j.at("lookLeft").get<int64_t>();
        if (j.find("lookRight") != j.end() && !j.at("lookRight").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookRight = j.at("lookRight").get<int64_t>();
        if (j.find("lookUp") != j.end() && !j.at("lookUp").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookUp = j.at("lookUp").get<int64_t>();
        if (j.find("zoomIn") != j.end() && !j.at("zoomIn").is_number_integer()) throw std::runtime_error("Expected integer");
        x.zoomIn = j.at("zoomIn").get<int64_t>();
        if (j.find("zoomOut") != j.end() && !j.at("zoomOut").is_number_integer()) throw std::runtime_error("Expected integer");
        x.zoomOut = j.at("zoomOut").get<int64_t>();
    }

    inline void to_json(json & j, const Keys & x) {
        j = json::object();
        j["lookDown"] = x.lookDown;
        j["lookLeft"] = x.lookLeft;
        j["lookRight"] = x.lookRight;
        j["lookUp"] = x.lookUp;
        j["zoomIn"] = x.zoomIn;
        j["zoomOut"] = x.zoomOut;
    }

    inline void from_json(const json & j, OtherAircraft& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        x.altM = j.at("altM").get<double>();
        x.callsign = j.at("callsign").get<std::string>();
        x.rangeM = j.at("rangeM").get<double>();
        x.rightShare = j.at("rightShare").get<double>();
        x.spanM = get_stack_optional<double>(j, "spanM");
        x.upShare = j.at("upShare").get<double>();
    }

    inline void to_json(json & j, const OtherAircraft & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["altM"] = x.altM;
        j["callsign"] = x.callsign;
        j["rangeM"] = x.rangeM;
        j["rightShare"] = x.rightShare;
        j["spanM"] = x.spanM;
        j["upShare"] = x.upShare;
    }

    inline void from_json(const json & j, OthersReport& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.at("aircraft").size() > 40) throw std::runtime_error("Too many items");
        x.aircraft = j.at("aircraft").get<std::vector<OtherAircraft>>();
        x.zoom = j.at("zoom").get<double>();
    }

    inline void to_json(json & j, const OthersReport & x) {
        j = json::object();
        j["aircraft"] = x.aircraft;
        j["zoom"] = x.zoom;
    }

    inline void from_json(const json & j, TargetReport& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        x.altM = get_stack_optional<double>(j, "altM");
        x.callsign = j.at("callsign").get<std::string>();
        x.phase = get_stack_optional<AircraftPhase>(j, "phase");
        x.rangeM = get_stack_optional<double>(j, "rangeM");
        x.rightShare = get_stack_optional<double>(j, "rightShare");
        x.spanM = get_stack_optional<double>(j, "spanM");
        x.state = j.at("state").get<TargetState>();
        x.upShare = get_stack_optional<double>(j, "upShare");
        x.zoom = get_stack_optional<double>(j, "zoom");
    }

    inline void to_json(json & j, const TargetReport & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["altM"] = x.altM;
        j["callsign"] = x.callsign;
        j["phase"] = x.phase;
        j["rangeM"] = x.rangeM;
        j["rightShare"] = x.rightShare;
        j["spanM"] = x.spanM;
        j["state"] = x.state;
        j["upShare"] = x.upShare;
        j["zoom"] = x.zoom;
    }

    inline void from_json(const json & j, XplaneState& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("acquireId") != j.end() && !j.at("acquireId").is_number_integer()) throw std::runtime_error("Expected integer");
        x.acquireId = j.at("acquireId").get<int64_t>();
        x.appliedSeq = get_stack_optional<int64_t>(j, "appliedSeq");
        x.camera = j.at("camera").get<CameraHold>();
        x.drawsLabels = get_stack_optional<bool>(j, "drawsLabels");
        x.gaze = get_stack_optional<XplaneGaze>(j, "gaze");
        x.keys = j.at("keys").get<Keys>();
        x.others = get_stack_optional<OthersReport>(j, "others");
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.target = get_stack_optional<TargetReport>(j, "target");
        x.type = j.at("type").get<XplaneStateType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
        x.view = j.at("view").get<View>();
    }

    inline void to_json(json & j, const XplaneState & x) {
        j = json::object();
        j["acquireId"] = x.acquireId;
        j["appliedSeq"] = x.appliedSeq;
        j["camera"] = x.camera;
        j["drawsLabels"] = x.drawsLabels;
        j["gaze"] = x.gaze;
        j["keys"] = x.keys;
        j["others"] = x.others;
        j["seq"] = x.seq;
        j["target"] = x.target;
        j["type"] = x.type;
        j["v"] = x.v;
        j["view"] = x.view;
    }

    inline void from_json(const json & j, NearbyAircraft& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        x.altM = j.at("altM").get<double>();
        x.bearingDeg = j.at("bearingDeg").get<double>();
        x.callsign = j.at("callsign").get<std::string>();
        x.headingDeg = get_stack_optional<double>(j, "headingDeg");
        x.phase = get_stack_optional<AircraftPhase>(j, "phase");
        x.rangeM = j.at("rangeM").get<double>();
    }

    inline void to_json(json & j, const NearbyAircraft & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["altM"] = x.altM;
        j["bearingDeg"] = x.bearingDeg;
        j["callsign"] = x.callsign;
        j["headingDeg"] = x.headingDeg;
        j["phase"] = x.phase;
        j["rangeM"] = x.rangeM;
    }

    inline void from_json(const json & j, XplaneNearby& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.at("aircraft").size() > 60) throw std::runtime_error("Too many items");
        x.aircraft = j.at("aircraft").get<std::vector<NearbyAircraft>>();
        x.type = j.at("type").get<XplaneNearbyType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const XplaneNearby & x) {
        j = json::object();
        j["aircraft"] = x.aircraft;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, LabelFlight& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.aircraftType = j.at("aircraftType").get<std::string>();
        x.callsign = j.at("callsign").get<std::string>();
        x.destination = j.at("destination").get<std::string>();
        x.operatorCode = j.at("operatorCode").get<std::string>();
        x.origin = j.at("origin").get<std::string>();
        x.radioCallsign = j.at("radioCallsign").get<std::string>();
        x.wake = j.at("wake").get<std::string>();
    }

    inline void to_json(json & j, const LabelFlight & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["callsign"] = x.callsign;
        j["destination"] = x.destination;
        j["operatorCode"] = x.operatorCode;
        j["origin"] = x.origin;
        j["radioCallsign"] = x.radioCallsign;
        j["wake"] = x.wake;
    }

    inline void from_json(const json & j, XplaneLabels& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.at("flights").size() > 41) throw std::runtime_error("Too many items");
        x.flights = j.at("flights").get<std::vector<LabelFlight>>();
        x.night = j.at("night").get<bool>();
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.style = get_stack_optional<LabelStyle>(j, "style");
        x.type = j.at("type").get<XplaneLabelsType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const XplaneLabels & x) {
        j = json::object();
        j["flights"] = x.flights;
        j["night"] = x.night;
        j["seq"] = x.seq;
        j["style"] = x.style;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, NamedView& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.name = j.at("name").get<std::string>();
        x.view = j.at("view").get<View>();
    }

    inline void to_json(json & j, const NamedView & x) {
        j = json::object();
        j["name"] = x.name;
        j["view"] = x.view;
    }

    inline void from_json(const json & j, AirportViews& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.defaultView = get_stack_optional<std::string>(j, "defaultView");
        x.icao = j.at("icao").get<std::string>();
        if (j.at("views").size() < 1) throw std::runtime_error("Too few items");
        if (j.at("views").size() > 100) throw std::runtime_error("Too many items");
        x.views = j.at("views").get<std::vector<NamedView>>();
    }

    inline void to_json(json & j, const AirportViews & x) {
        j = json::object();
        j["defaultView"] = x.defaultView;
        j["icao"] = x.icao;
        j["views"] = x.views;
    }

    inline void from_json(const json & j, SavedViews& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.at("airports").size() > 500) throw std::runtime_error("Too many items");
        x.airports = j.at("airports").get<std::vector<AirportViews>>();
        x.cinematic = get_stack_optional<bool>(j, "cinematic");
        x.panDegPerSecond = get_stack_optional<double>(j, "panDegPerSecond");
        x.rangeNm = get_stack_optional<double>(j, "rangeNm");
        x.voiceStaySeconds = get_stack_optional<double>(j, "voiceStaySeconds");
    }

    inline void to_json(json & j, const SavedViews & x) {
        j = json::object();
        j["airports"] = x.airports;
        j["cinematic"] = x.cinematic;
        j["panDegPerSecond"] = x.panDegPerSecond;
        j["rangeNm"] = x.rangeNm;
        j["voiceStaySeconds"] = x.voiceStaySeconds;
    }

    inline void from_json(const json & j, EsFlight& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        x.callsign = j.at("callsign").get<std::string>();
        x.destination = get_stack_optional<std::string>(j, "destination");
        x.origin = get_stack_optional<std::string>(j, "origin");
        x.wake = get_stack_optional<std::string>(j, "wake");
    }

    inline void to_json(json & j, const EsFlight & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["callsign"] = x.callsign;
        j["destination"] = x.destination;
        j["origin"] = x.origin;
        j["wake"] = x.wake;
    }

    inline void from_json(const json & j, EsCommand& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.altM = get_stack_optional<double>(j, "altM");
        x.autoZoom = get_stack_optional<EsAutoZoom>(j, "autoZoom");
        x.callsign = get_stack_optional<std::string>(j, "callsign");
        x.cinematic = get_stack_optional<bool>(j, "cinematic");
        x.icao = get_stack_optional<std::string>(j, "icao");
        x.kind = j.at("kind").get<EsRequestKind>();
        x.label = get_stack_optional<EsLabel>(j, "label");
        x.latDeg = get_stack_optional<double>(j, "latDeg");
        x.lonDeg = get_stack_optional<double>(j, "lonDeg");
        x.newName = get_stack_optional<std::string>(j, "newName");
        x.panDegPerSecond = get_stack_optional<double>(j, "panDegPerSecond");
        x.rangeNm = get_stack_optional<double>(j, "rangeNm");
        x.ui = get_stack_optional<bool>(j, "ui");
        x.view = get_stack_optional<std::string>(j, "view");
        x.voice = get_stack_optional<bool>(j, "voice");
        x.voiceStaySeconds = get_stack_optional<double>(j, "voiceStaySeconds");
    }

    inline void to_json(json & j, const EsCommand & x) {
        j = json::object();
        j["altM"] = x.altM;
        j["autoZoom"] = x.autoZoom;
        j["callsign"] = x.callsign;
        j["cinematic"] = x.cinematic;
        j["icao"] = x.icao;
        j["kind"] = x.kind;
        j["label"] = x.label;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
        j["newName"] = x.newName;
        j["panDegPerSecond"] = x.panDegPerSecond;
        j["rangeNm"] = x.rangeNm;
        j["ui"] = x.ui;
        j["view"] = x.view;
        j["voice"] = x.voice;
        j["voiceStaySeconds"] = x.voiceStaySeconds;
    }

    inline void from_json(const json & j, EsRequest& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.flight = get_stack_optional<EsFlight>(j, "flight");
        x.processId = get_stack_optional<int64_t>(j, "processId");
        x.request = get_stack_optional<EsCommand>(j, "request");
        if (j.find("requestId") != j.end() && !j.at("requestId").is_number_integer()) throw std::runtime_error("Expected integer");
        x.requestId = j.at("requestId").get<int64_t>();
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.transmitting = get_stack_optional<std::vector<std::string>>(j, "transmitting");
        x.type = j.at("type").get<EsRequestType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const EsRequest & x) {
        j = json::object();
        j["flight"] = x.flight;
        j["processId"] = x.processId;
        j["request"] = x.request;
        j["requestId"] = x.requestId;
        j["seq"] = x.seq;
        j["transmitting"] = x.transmitting;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, EsCamera& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.headingDeg = j.at("headingDeg").get<double>();
        x.latDeg = j.at("latDeg").get<double>();
        x.lonDeg = j.at("lonDeg").get<double>();
    }

    inline void to_json(json & j, const EsCamera & x) {
        j = json::object();
        j["headingDeg"] = x.headingDeg;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
    }

    inline void from_json(const json & j, EsSavedView& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.active = j.at("active").get<bool>();
        x.headingDeg = j.at("headingDeg").get<double>();
        x.icao = j.at("icao").get<std::string>();
        x.latDeg = j.at("latDeg").get<double>();
        x.lonDeg = j.at("lonDeg").get<double>();
        x.name = j.at("name").get<std::string>();
    }

    inline void to_json(json & j, const EsSavedView & x) {
        j = json::object();
        j["active"] = x.active;
        j["headingDeg"] = x.headingDeg;
        j["icao"] = x.icao;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
        j["name"] = x.name;
    }

    inline void from_json(const json & j, EsStatus& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("answeredId") != j.end() && !j.at("answeredId").is_number_integer()) throw std::runtime_error("Expected integer");
        x.answeredId = j.at("answeredId").get<int64_t>();
        x.camera = get_stack_optional<EsCamera>(j, "camera");
        x.following = get_stack_optional<std::string>(j, "following");
        if (j.at("lines").size() > 20) throw std::runtime_error("Too many items");
        x.lines = j.at("lines").get<std::vector<std::string>>();
        if (j.find("messageId") != j.end() && !j.at("messageId").is_number_integer()) throw std::runtime_error("Expected integer");
        x.messageId = j.at("messageId").get<int64_t>();
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.type = j.at("type").get<EsStatusType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
        x.views = get_stack_optional<std::vector<EsSavedView>>(j, "views");
    }

    inline void to_json(json & j, const EsStatus & x) {
        j = json::object();
        j["answeredId"] = x.answeredId;
        j["camera"] = x.camera;
        j["following"] = x.following;
        j["lines"] = x.lines;
        j["messageId"] = x.messageId;
        j["seq"] = x.seq;
        j["type"] = x.type;
        j["v"] = x.v;
        j["views"] = x.views;
    }

    inline void from_json(const json & j, BrowserSelection& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("callsign");
        x.callsign = get_stack_optional<std::string>(j, "callsign");
        x.reader = j.at("reader").get<BrowserReader>();
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        j.at("site");
        x.site = get_stack_optional<std::string>(j, "site");
        x.type = j.at("type").get<BrowserSelectionType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const BrowserSelection & x) {
        j = json::object();
        j["callsign"] = x.callsign;
        j["reader"] = x.reader;
        j["seq"] = x.seq;
        j["site"] = x.site;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, BrowserView& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.icao = j.at("icao").get<std::string>();
        x.name = j.at("name").get<std::string>();
    }

    inline void to_json(json & j, const BrowserView & x) {
        j = json::object();
        j["icao"] = x.icao;
        j["name"] = x.name;
    }

    inline void from_json(const json & j, BrowserRequest& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("autoZoom");
        x.autoZoom = get_stack_optional<EsAutoZoom>(j, "autoZoom");
        j.at("hold");
        x.hold = get_stack_optional<bool>(j, "hold");
        j.at("label");
        x.label = get_stack_optional<BrowserLabel>(j, "label");
        j.at("load");
        x.load = get_stack_optional<BrowserView>(j, "load");
        j.at("save");
        x.save = get_stack_optional<BrowserView>(j, "save");
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.type = j.at("type").get<BrowserRequestType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const BrowserRequest & x) {
        j = json::object();
        j["autoZoom"] = x.autoZoom;
        j["hold"] = x.hold;
        j["label"] = x.label;
        j["load"] = x.load;
        j["save"] = x.save;
        j["seq"] = x.seq;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, BrowserCameraAt& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("following");
        x.following = get_stack_optional<std::string>(j, "following");
        x.headingDeg = j.at("headingDeg").get<double>();
        x.latDeg = j.at("latDeg").get<double>();
        x.lonDeg = j.at("lonDeg").get<double>();
    }

    inline void to_json(json & j, const BrowserCameraAt & x) {
        j = json::object();
        j["following"] = x.following;
        j["headingDeg"] = x.headingDeg;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
    }

    inline void from_json(const json & j, BrowserSavedView& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.headingDeg = j.at("headingDeg").get<double>();
        x.icao = j.at("icao").get<std::string>();
        x.latDeg = j.at("latDeg").get<double>();
        x.lonDeg = j.at("lonDeg").get<double>();
        x.name = j.at("name").get<std::string>();
    }

    inline void to_json(json & j, const BrowserSavedView & x) {
        j = json::object();
        j["headingDeg"] = x.headingDeg;
        j["icao"] = x.icao;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
        j["name"] = x.name;
    }

    inline void from_json(const json & j, BrowserStatus& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("airport");
        x.airport = get_stack_optional<std::string>(j, "airport");
        j.at("answer");
        x.answer = get_stack_optional<std::string>(j, "answer");
        j.at("at");
        x.at = get_stack_optional<BrowserView>(j, "at");
        x.autoZoom = j.at("autoZoom").get<EsAutoZoom>();
        x.camera = j.at("camera").get<BrowserCamera>();
        j.at("cameraAt");
        x.cameraAt = get_stack_optional<BrowserCameraAt>(j, "cameraAt");
        x.label = j.at("label").get<BrowserLabel>();
        j.at("labelNote");
        x.labelNote = get_stack_optional<std::string>(j, "labelNote");
        j.at("reason");
        x.reason = get_stack_optional<std::string>(j, "reason");
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        j.at("tracking");
        x.tracking = get_stack_optional<std::string>(j, "tracking");
        x.type = j.at("type").get<BrowserStatusType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
        if (j.at("views").size() > 200) throw std::runtime_error("Too many items");
        x.views = j.at("views").get<std::vector<BrowserSavedView>>();
    }

    inline void to_json(json & j, const BrowserStatus & x) {
        j = json::object();
        j["airport"] = x.airport;
        j["answer"] = x.answer;
        j["at"] = x.at;
        j["autoZoom"] = x.autoZoom;
        j["camera"] = x.camera;
        j["cameraAt"] = x.cameraAt;
        j["label"] = x.label;
        j["labelNote"] = x.labelNote;
        j["reason"] = x.reason;
        j["seq"] = x.seq;
        j["tracking"] = x.tracking;
        j["type"] = x.type;
        j["v"] = x.v;
        j["views"] = x.views;
    }

    inline void from_json(const json & j, DeckPress& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("lookRight") != j.end() && !j.at("lookRight").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookRight = j.at("lookRight").get<int64_t>();
        if (j.find("lookUp") != j.end() && !j.at("lookUp").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookUp = j.at("lookUp").get<int64_t>();
        if (j.find("zoomIn") != j.end() && !j.at("zoomIn").is_number_integer()) throw std::runtime_error("Expected integer");
        x.zoomIn = j.at("zoomIn").get<int64_t>();
    }

    inline void to_json(json & j, const DeckPress & x) {
        j = json::object();
        j["lookRight"] = x.lookRight;
        j["lookUp"] = x.lookUp;
        j["zoomIn"] = x.zoomIn;
    }

    inline void from_json(const json & j, DeckRequest& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("command");
        x.command = get_stack_optional<std::string>(j, "command");
        x.nearby = j.at("nearby").get<bool>();
        j.at("press");
        x.press = get_stack_optional<DeckPress>(j, "press");
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.type = j.at("type").get<DeckRequestType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const DeckRequest & x) {
        j = json::object();
        j["command"] = x.command;
        j["nearby"] = x.nearby;
        j["press"] = x.press;
        j["seq"] = x.seq;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, DeckFollowing& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("aircraftType");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        x.callsign = j.at("callsign").get<std::string>();
        j.at("distanceNm");
        x.distanceNm = get_stack_optional<double>(j, "distanceNm");
        x.found = j.at("found").get<bool>();
        x.phase = get_stack_optional<AircraftPhase>(j, "phase");
    }

    inline void to_json(json & j, const DeckFollowing & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["callsign"] = x.callsign;
        j["distanceNm"] = x.distanceNm;
        j["found"] = x.found;
        j["phase"] = x.phase;
    }

    inline void from_json(const json & j, DeckAircraft& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("aircraftType");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        x.callsign = j.at("callsign").get<std::string>();
        x.distanceNm = j.at("distanceNm").get<double>();
        j.at("headingDeg");
        x.headingDeg = get_stack_optional<double>(j, "headingDeg");
        j.at("phase");
        x.phase = get_stack_optional<AircraftPhase>(j, "phase");
    }

    inline void to_json(json & j, const DeckAircraft & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["callsign"] = x.callsign;
        j["distanceNm"] = x.distanceNm;
        j["headingDeg"] = x.headingDeg;
        j["phase"] = x.phase;
    }

    inline void from_json(const json & j, DeckView& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.headingDeg = j.at("headingDeg").get<double>();
        x.icao = j.at("icao").get<std::string>();
        x.name = j.at("name").get<std::string>();
    }

    inline void to_json(json & j, const DeckView & x) {
        j = json::object();
        j["headingDeg"] = x.headingDeg;
        j["icao"] = x.icao;
        j["name"] = x.name;
    }

    inline void from_json(const json & j, DeckStatus& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("airport");
        x.airport = get_stack_optional<std::string>(j, "airport");
        j.at("at");
        x.at = get_stack_optional<BrowserView>(j, "at");
        x.autoZoom = j.at("autoZoom").get<EsAutoZoom>();
        x.camera = j.at("camera").get<BrowserCamera>();
        x.cinematic = j.at("cinematic").get<bool>();
        j.at("following");
        x.following = get_stack_optional<DeckFollowing>(j, "following");
        x.label = j.at("label").get<BrowserLabel>();
        x.labelLook = j.at("labelLook").get<DeckLabelLook>();
        x.labelStyle = j.at("labelStyle").get<LabelStyle>();
        x.moved = j.at("moved").get<bool>();
        if (j.at("nearby").size() > 60) throw std::runtime_error("Too many items");
        x.nearby = j.at("nearby").get<std::vector<DeckAircraft>>();
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        x.sim = j.at("sim").get<bool>();
        x.type = j.at("type").get<DeckStatusType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
        if (j.at("views").size() > 200) throw std::runtime_error("Too many items");
        x.views = j.at("views").get<std::vector<DeckView>>();
        j.at("zoom");
        x.zoom = get_stack_optional<double>(j, "zoom");
    }

    inline void to_json(json & j, const DeckStatus & x) {
        j = json::object();
        j["airport"] = x.airport;
        j["at"] = x.at;
        j["autoZoom"] = x.autoZoom;
        j["camera"] = x.camera;
        j["cinematic"] = x.cinematic;
        j["following"] = x.following;
        j["label"] = x.label;
        j["labelLook"] = x.labelLook;
        j["labelStyle"] = x.labelStyle;
        j["moved"] = x.moved;
        j["nearby"] = x.nearby;
        j["seq"] = x.seq;
        j["sim"] = x.sim;
        j["type"] = x.type;
        j["v"] = x.v;
        j["views"] = x.views;
        j["zoom"] = x.zoom;
    }

    inline void from_json(const json & j, UiNewMap& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.rangeNm = j.at("rangeNm").get<double>();
        if (j.at("rangesNm").size() < 4) throw std::runtime_error("Too few items");
        if (j.at("rangesNm").size() > 4) throw std::runtime_error("Too many items");
        x.rangesNm = j.at("rangesNm").get<std::vector<double>>();
        x.shown = j.at("shown").get<bool>();
    }

    inline void to_json(json & j, const UiNewMap & x) {
        j = json::object();
        j["rangeNm"] = x.rangeNm;
        j["rangesNm"] = x.rangesNm;
        j["shown"] = x.shown;
    }

    inline void from_json(const json & j, UiPress& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("lookRight") != j.end() && !j.at("lookRight").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookRight = j.at("lookRight").get<int64_t>();
        if (j.find("lookUp") != j.end() && !j.at("lookUp").is_number_integer()) throw std::runtime_error("Expected integer");
        x.lookUp = j.at("lookUp").get<int64_t>();
        if (j.find("zoomIn") != j.end() && !j.at("zoomIn").is_number_integer()) throw std::runtime_error("Expected integer");
        x.zoomIn = j.at("zoomIn").get<int64_t>();
    }

    inline void to_json(json & j, const UiPress & x) {
        j = json::object();
        j["lookRight"] = x.lookRight;
        j["lookUp"] = x.lookUp;
        j["zoomIn"] = x.zoomIn;
    }

    inline void from_json(const json & j, UiRequest& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("command");
        x.command = get_stack_optional<std::string>(j, "command");
        if (j.find("id") != j.end() && !j.at("id").is_number_integer()) throw std::runtime_error("Expected integer");
        x.id = j.at("id").get<int64_t>();
        j.at("map");
        x.map = get_stack_optional<UiNewMap>(j, "map");
        j.at("press");
        x.press = get_stack_optional<UiPress>(j, "press");
        j.at("theme");
        x.theme = get_stack_optional<UiTheme>(j, "theme");
        x.type = j.at("type").get<UiRequestType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const UiRequest & x) {
        j = json::object();
        j["command"] = x.command;
        j["id"] = x.id;
        j["map"] = x.map;
        j["press"] = x.press;
        j["theme"] = x.theme;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, UiAnswer& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("id") != j.end() && !j.at("id").is_number_integer()) throw std::runtime_error("Expected integer");
        x.id = j.at("id").get<int64_t>();
        if (j.at("lines").size() > 100) throw std::runtime_error("Too many items");
        x.lines = j.at("lines").get<std::vector<std::string>>();
    }

    inline void to_json(json & j, const UiAnswer & x) {
        j = json::object();
        j["id"] = x.id;
        j["lines"] = x.lines;
    }

    inline void from_json(const json & j, UiCameraAt& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.headingDeg = j.at("headingDeg").get<double>();
        x.latDeg = j.at("latDeg").get<double>();
        x.lonDeg = j.at("lonDeg").get<double>();
        x.widthDeg = j.at("widthDeg").get<double>();
    }

    inline void to_json(json & j, const UiCameraAt & x) {
        j = json::object();
        j["headingDeg"] = x.headingDeg;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
        j["widthDeg"] = x.widthDeg;
    }

    inline void from_json(const json & j, UiFollowing& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("aircraftType");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        j.at("altitudeFt");
        x.altitudeFt = get_stack_optional<int64_t>(j, "altitudeFt");
        x.callsign = j.at("callsign").get<std::string>();
        j.at("destination");
        x.destination = get_stack_optional<std::string>(j, "destination");
        j.at("distanceNm");
        x.distanceNm = get_stack_optional<double>(j, "distanceNm");
        x.found = j.at("found").get<bool>();
        j.at("origin");
        x.origin = get_stack_optional<std::string>(j, "origin");
        x.phase = get_stack_optional<AircraftPhase>(j, "phase");
    }

    inline void to_json(json & j, const UiFollowing & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["altitudeFt"] = x.altitudeFt;
        j["callsign"] = x.callsign;
        j["destination"] = x.destination;
        j["distanceNm"] = x.distanceNm;
        j["found"] = x.found;
        j["origin"] = x.origin;
        j["phase"] = x.phase;
    }

    inline void from_json(const json & j, UiMap& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.rangeNm = j.at("rangeNm").get<double>();
        if (j.at("rangesNm").size() < 4) throw std::runtime_error("Too few items");
        if (j.at("rangesNm").size() > 4) throw std::runtime_error("Too many items");
        x.rangesNm = j.at("rangesNm").get<std::vector<double>>();
        x.shown = j.at("shown").get<bool>();
    }

    inline void to_json(json & j, const UiMap & x) {
        j = json::object();
        j["rangeNm"] = x.rangeNm;
        j["rangesNm"] = x.rangesNm;
        j["shown"] = x.shown;
    }

    inline void from_json(const json & j, UiAircraft& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("aircraftType");
        x.aircraftType = get_stack_optional<std::string>(j, "aircraftType");
        j.at("altitudeFt");
        x.altitudeFt = get_stack_optional<int64_t>(j, "altitudeFt");
        x.bearingDeg = j.at("bearingDeg").get<double>();
        x.callsign = j.at("callsign").get<std::string>();
        j.at("destination");
        x.destination = get_stack_optional<std::string>(j, "destination");
        x.distanceNm = j.at("distanceNm").get<double>();
        j.at("headingDeg");
        x.headingDeg = get_stack_optional<double>(j, "headingDeg");
        j.at("origin");
        x.origin = get_stack_optional<std::string>(j, "origin");
        j.at("phase");
        x.phase = get_stack_optional<AircraftPhase>(j, "phase");
    }

    inline void to_json(json & j, const UiAircraft & x) {
        j = json::object();
        j["aircraftType"] = x.aircraftType;
        j["altitudeFt"] = x.altitudeFt;
        j["bearingDeg"] = x.bearingDeg;
        j["callsign"] = x.callsign;
        j["destination"] = x.destination;
        j["distanceNm"] = x.distanceNm;
        j["headingDeg"] = x.headingDeg;
        j["origin"] = x.origin;
        j["phase"] = x.phase;
    }

    inline void from_json(const json & j, UiPhone& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("address");
        x.address = get_stack_optional<std::string>(j, "address");
        j.at("code");
        x.code = get_stack_optional<std::string>(j, "code");
        if (j.find("connected") != j.end() && !j.at("connected").is_number_integer()) throw std::runtime_error("Expected integer");
        x.connected = j.at("connected").get<int64_t>();
        j.at("failure");
        x.failure = get_stack_optional<std::string>(j, "failure");
        x.on = j.at("on").get<bool>();
        if (j.find("paired") != j.end() && !j.at("paired").is_number_integer()) throw std::runtime_error("Expected integer");
        x.paired = j.at("paired").get<int64_t>();
    }

    inline void to_json(json & j, const UiPhone & x) {
        j = json::object();
        j["address"] = x.address;
        j["code"] = x.code;
        j["connected"] = x.connected;
        j["failure"] = x.failure;
        j["on"] = x.on;
        j["paired"] = x.paired;
    }

    inline void from_json(const json & j, UiView& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.headingDeg = j.at("headingDeg").get<double>();
        x.icao = j.at("icao").get<std::string>();
        x.isDefault = j.at("isDefault").get<bool>();
        x.latDeg = j.at("latDeg").get<double>();
        x.lonDeg = j.at("lonDeg").get<double>();
        x.name = j.at("name").get<std::string>();
    }

    inline void to_json(json & j, const UiView & x) {
        j = json::object();
        j["headingDeg"] = x.headingDeg;
        j["icao"] = x.icao;
        j["isDefault"] = x.isDefault;
        j["latDeg"] = x.latDeg;
        j["lonDeg"] = x.lonDeg;
        j["name"] = x.name;
    }

    inline void from_json(const json & j, UiState& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("airport");
        x.airport = get_stack_optional<std::string>(j, "airport");
        j.at("answer");
        x.answer = get_stack_optional<UiAnswer>(j, "answer");
        j.at("at");
        x.at = get_stack_optional<BrowserView>(j, "at");
        x.autoZoom = j.at("autoZoom").get<EsAutoZoom>();
        x.camera = j.at("camera").get<BrowserCamera>();
        j.at("cameraAt");
        x.cameraAt = get_stack_optional<UiCameraAt>(j, "cameraAt");
        x.cinematic = j.at("cinematic").get<bool>();
        x.euroScope = j.at("euroScope").get<bool>();
        j.at("following");
        x.following = get_stack_optional<UiFollowing>(j, "following");
        x.label = j.at("label").get<BrowserLabel>();
        x.labelLook = j.at("labelLook").get<DeckLabelLook>();
        j.at("labelNote");
        x.labelNote = get_stack_optional<std::string>(j, "labelNote");
        x.labelStyle = j.at("labelStyle").get<LabelStyle>();
        j.at("lost");
        x.lost = get_stack_optional<std::string>(j, "lost");
        x.map = j.at("map").get<UiMap>();
        x.moved = j.at("moved").get<bool>();
        if (j.at("nearby").size() > 60) throw std::runtime_error("Too many items");
        x.nearby = j.at("nearby").get<std::vector<UiAircraft>>();
        x.panDegPerSecond = j.at("panDegPerSecond").get<double>();
        j.at("phone");
        x.phone = get_stack_optional<UiPhone>(j, "phone");
        x.rangeNm = j.at("rangeNm").get<double>();
        if (j.find("seq") != j.end() && !j.at("seq").is_number_integer()) throw std::runtime_error("Expected integer");
        x.seq = j.at("seq").get<int64_t>();
        j.at("sim");
        x.sim = get_stack_optional<UiSim>(j, "sim");
        x.theme = j.at("theme").get<UiTheme>();
        x.type = j.at("type").get<UiStateType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
        if (j.at("views").size() > 200) throw std::runtime_error("Too many items");
        x.views = j.at("views").get<std::vector<UiView>>();
        j.at("zoom");
        x.zoom = get_stack_optional<double>(j, "zoom");
    }

    inline void to_json(json & j, const UiState & x) {
        j = json::object();
        j["airport"] = x.airport;
        j["answer"] = x.answer;
        j["at"] = x.at;
        j["autoZoom"] = x.autoZoom;
        j["camera"] = x.camera;
        j["cameraAt"] = x.cameraAt;
        j["cinematic"] = x.cinematic;
        j["euroScope"] = x.euroScope;
        j["following"] = x.following;
        j["label"] = x.label;
        j["labelLook"] = x.labelLook;
        j["labelNote"] = x.labelNote;
        j["labelStyle"] = x.labelStyle;
        j["lost"] = x.lost;
        j["map"] = x.map;
        j["moved"] = x.moved;
        j["nearby"] = x.nearby;
        j["panDegPerSecond"] = x.panDegPerSecond;
        j["phone"] = x.phone;
        j["rangeNm"] = x.rangeNm;
        j["seq"] = x.seq;
        j["sim"] = x.sim;
        j["theme"] = x.theme;
        j["type"] = x.type;
        j["v"] = x.v;
        j["views"] = x.views;
        j["zoom"] = x.zoom;
    }

    inline void from_json(const json & j, UiLogLine& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        if (j.find("at") != j.end() && !j.at("at").is_number_integer()) throw std::runtime_error("Expected integer");
        x.at = j.at("at").get<int64_t>();
        x.text = j.at("text").get<std::string>();
    }

    inline void to_json(json & j, const UiLogLine & x) {
        j = json::object();
        j["at"] = x.at;
        j["text"] = x.text;
    }

    inline void from_json(const json & j, UiLog& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        x.fresh = j.at("fresh").get<bool>();
        x.lines = j.at("lines").get<std::vector<UiLogLine>>();
        x.type = j.at("type").get<UiLogType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const UiLog & x) {
        j = json::object();
        j["fresh"] = x.fresh;
        j["lines"] = x.lines;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, PhoneHello& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("code");
        x.code = get_stack_optional<std::string>(j, "code");
        j.at("key");
        x.key = get_stack_optional<std::string>(j, "key");
        x.type = j.at("type").get<PhoneHelloType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const PhoneHello & x) {
        j = json::object();
        j["code"] = x.code;
        j["key"] = x.key;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, PhoneWelcome& x) {
        if (!j.is_object()) throw std::runtime_error("Expected object");
        j.at("key");
        x.key = get_stack_optional<std::string>(j, "key");
        j.at("refused");
        x.refused = get_stack_optional<std::string>(j, "refused");
        x.run = j.at("run").get<std::string>();
        x.type = j.at("type").get<PhoneWelcomeType>();
        if (j.find("v") != j.end() && !j.at("v").is_number_integer()) throw std::runtime_error("Expected integer");
        x.v = j.at("v").get<int64_t>();
    }

    inline void to_json(json & j, const PhoneWelcome & x) {
        j = json::object();
        j["key"] = x.key;
        j["refused"] = x.refused;
        j["run"] = x.run;
        j["type"] = x.type;
        j["v"] = x.v;
    }

    inline void from_json(const json & j, Others & x) {
        if (j == "active") x = Others::ACTIVE;
        else if (j == "all") x = Others::ALL;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"Others\""); }
    }

    inline void to_json(json & j, const Others & x) {
        switch (x) {
            case Others::ACTIVE: j = "active"; break;
            case Others::ALL: j = "all"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"Others\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, IntentType & x) {
        if (j == "intent") x = IntentType::INTENT;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"IntentType\""); }
    }

    inline void to_json(json & j, const IntentType & x) {
        switch (x) {
            case IntentType::INTENT: j = "intent"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"IntentType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, CameraHold & x) {
        if (j == "free") x = CameraHold::FREE;
        else if (j == "held") x = CameraHold::HELD;
        else if (j == "lost") x = CameraHold::LOST;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"CameraHold\""); }
    }

    inline void to_json(json & j, const CameraHold & x) {
        switch (x) {
            case CameraHold::FREE: j = "free"; break;
            case CameraHold::HELD: j = "held"; break;
            case CameraHold::LOST: j = "lost"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"CameraHold\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, AircraftPhase & x) {
        if (j == "stand") x = AircraftPhase::STAND;
        else if (j == "taxi") x = AircraftPhase::TAXI;
        else if (j == "departing") x = AircraftPhase::DEPARTING;
        else if (j == "approach") x = AircraftPhase::APPROACH;
        else if (j == "flying") x = AircraftPhase::FLYING;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"AircraftPhase\""); }
    }

    inline void to_json(json & j, const AircraftPhase & x) {
        switch (x) {
            case AircraftPhase::STAND: j = "stand"; break;
            case AircraftPhase::TAXI: j = "taxi"; break;
            case AircraftPhase::DEPARTING: j = "departing"; break;
            case AircraftPhase::APPROACH: j = "approach"; break;
            case AircraftPhase::FLYING: j = "flying"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"AircraftPhase\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, TargetState & x) {
        if (j == "tracking") x = TargetState::TRACKING;
        else if (j == "notFound") x = TargetState::NOT_FOUND;
        else if (j == "badPosition") x = TargetState::BAD_POSITION;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"TargetState\""); }
    }

    inline void to_json(json & j, const TargetState & x) {
        switch (x) {
            case TargetState::TRACKING: j = "tracking"; break;
            case TargetState::NOT_FOUND: j = "notFound"; break;
            case TargetState::BAD_POSITION: j = "badPosition"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"TargetState\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, XplaneStateType & x) {
        if (j == "xplaneState") x = XplaneStateType::XPLANE_STATE;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"XplaneStateType\""); }
    }

    inline void to_json(json & j, const XplaneStateType & x) {
        switch (x) {
            case XplaneStateType::XPLANE_STATE: j = "xplaneState"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"XplaneStateType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, XplaneNearbyType & x) {
        if (j == "xplaneNearby") x = XplaneNearbyType::XPLANE_NEARBY;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"XplaneNearbyType\""); }
    }

    inline void to_json(json & j, const XplaneNearbyType & x) {
        switch (x) {
            case XplaneNearbyType::XPLANE_NEARBY: j = "xplaneNearby"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"XplaneNearbyType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, LabelStyle & x) {
        if (j == "card") x = LabelStyle::CARD;
        else if (j == "radar") x = LabelStyle::RADAR;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"LabelStyle\""); }
    }

    inline void to_json(json & j, const LabelStyle & x) {
        switch (x) {
            case LabelStyle::CARD: j = "card"; break;
            case LabelStyle::RADAR: j = "radar"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"LabelStyle\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, XplaneLabelsType & x) {
        if (j == "xplaneLabels") x = XplaneLabelsType::XPLANE_LABELS;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"XplaneLabelsType\""); }
    }

    inline void to_json(json & j, const XplaneLabelsType & x) {
        switch (x) {
            case XplaneLabelsType::XPLANE_LABELS: j = "xplaneLabels"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"XplaneLabelsType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, EsAutoZoom & x) {
        if (j == "off") x = EsAutoZoom::OFF;
        else if (j == "on") x = EsAutoZoom::ON;
        else if (j == "spotter") x = EsAutoZoom::SPOTTER;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"EsAutoZoom\""); }
    }

    inline void to_json(json & j, const EsAutoZoom & x) {
        switch (x) {
            case EsAutoZoom::OFF: j = "off"; break;
            case EsAutoZoom::ON: j = "on"; break;
            case EsAutoZoom::SPOTTER: j = "spotter"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"EsAutoZoom\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, EsRequestKind & x) {
        static std::unordered_map<std::string, EsRequestKind> enumValues {
            {"acquire", EsRequestKind::ACQUIRE},
            {"release", EsRequestKind::RELEASE},
            {"none", EsRequestKind::NONE},
            {"track", EsRequestKind::TRACK},
            {"range", EsRequestKind::RANGE},
            {"ui", EsRequestKind::UI},
            {"autozoom", EsRequestKind::AUTOZOOM},
            {"cinematic", EsRequestKind::CINEMATIC},
            {"voice", EsRequestKind::VOICE},
            {"position", EsRequestKind::POSITION},
            {"positionSave", EsRequestKind::POSITION_SAVE},
            {"positionLoad", EsRequestKind::POSITION_LOAD},
            {"positionList", EsRequestKind::POSITION_LIST},
            {"positionDefault", EsRequestKind::POSITION_DEFAULT},
            {"positionRename", EsRequestKind::POSITION_RENAME},
            {"positionDelete", EsRequestKind::POSITION_DELETE},
            {"label", EsRequestKind::LABEL},
            {"reset", EsRequestKind::RESET},
            {"status", EsRequestKind::STATUS},
        };
        auto iter = enumValues.find(j.get<std::string>());
        if (iter != enumValues.end()) {
            x = iter->second;
        }
        else { throw std::runtime_error("Cannot deserialize to enumeration \"EsRequestKind\""); }
    }

    inline void to_json(json & j, const EsRequestKind & x) {
        switch (x) {
            case EsRequestKind::ACQUIRE: j = "acquire"; break;
            case EsRequestKind::RELEASE: j = "release"; break;
            case EsRequestKind::NONE: j = "none"; break;
            case EsRequestKind::TRACK: j = "track"; break;
            case EsRequestKind::RANGE: j = "range"; break;
            case EsRequestKind::UI: j = "ui"; break;
            case EsRequestKind::AUTOZOOM: j = "autozoom"; break;
            case EsRequestKind::CINEMATIC: j = "cinematic"; break;
            case EsRequestKind::VOICE: j = "voice"; break;
            case EsRequestKind::POSITION: j = "position"; break;
            case EsRequestKind::POSITION_SAVE: j = "positionSave"; break;
            case EsRequestKind::POSITION_LOAD: j = "positionLoad"; break;
            case EsRequestKind::POSITION_LIST: j = "positionList"; break;
            case EsRequestKind::POSITION_DEFAULT: j = "positionDefault"; break;
            case EsRequestKind::POSITION_RENAME: j = "positionRename"; break;
            case EsRequestKind::POSITION_DELETE: j = "positionDelete"; break;
            case EsRequestKind::LABEL: j = "label"; break;
            case EsRequestKind::RESET: j = "reset"; break;
            case EsRequestKind::STATUS: j = "status"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"EsRequestKind\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, EsLabel & x) {
        if (j == "off") x = EsLabel::OFF;
        else if (j == "on") x = EsLabel::ON;
        else if (j == "active") x = EsLabel::ACTIVE;
        else if (j == "all") x = EsLabel::ALL;
        else if (j == "auto") x = EsLabel::AUTO;
        else if (j == "day") x = EsLabel::DAY;
        else if (j == "night") x = EsLabel::NIGHT;
        else if (j == "card") x = EsLabel::CARD;
        else if (j == "radar") x = EsLabel::RADAR;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"EsLabel\""); }
    }

    inline void to_json(json & j, const EsLabel & x) {
        switch (x) {
            case EsLabel::OFF: j = "off"; break;
            case EsLabel::ON: j = "on"; break;
            case EsLabel::ACTIVE: j = "active"; break;
            case EsLabel::ALL: j = "all"; break;
            case EsLabel::AUTO: j = "auto"; break;
            case EsLabel::DAY: j = "day"; break;
            case EsLabel::NIGHT: j = "night"; break;
            case EsLabel::CARD: j = "card"; break;
            case EsLabel::RADAR: j = "radar"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"EsLabel\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, EsRequestType & x) {
        if (j == "esRequest") x = EsRequestType::ES_REQUEST;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"EsRequestType\""); }
    }

    inline void to_json(json & j, const EsRequestType & x) {
        switch (x) {
            case EsRequestType::ES_REQUEST: j = "esRequest"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"EsRequestType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, EsStatusType & x) {
        if (j == "esStatus") x = EsStatusType::ES_STATUS;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"EsStatusType\""); }
    }

    inline void to_json(json & j, const EsStatusType & x) {
        switch (x) {
            case EsStatusType::ES_STATUS: j = "esStatus"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"EsStatusType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, BrowserReader & x) {
        if (j == "ok") x = BrowserReader::OK;
        else if (j == "broken") x = BrowserReader::BROKEN;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"BrowserReader\""); }
    }

    inline void to_json(json & j, const BrowserReader & x) {
        switch (x) {
            case BrowserReader::OK: j = "ok"; break;
            case BrowserReader::BROKEN: j = "broken"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"BrowserReader\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, BrowserSelectionType & x) {
        if (j == "browserSelection") x = BrowserSelectionType::BROWSER_SELECTION;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"BrowserSelectionType\""); }
    }

    inline void to_json(json & j, const BrowserSelectionType & x) {
        switch (x) {
            case BrowserSelectionType::BROWSER_SELECTION: j = "browserSelection"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"BrowserSelectionType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, BrowserLabel & x) {
        if (j == "off") x = BrowserLabel::OFF;
        else if (j == "on") x = BrowserLabel::ON;
        else if (j == "active") x = BrowserLabel::ACTIVE;
        else if (j == "all") x = BrowserLabel::ALL;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"BrowserLabel\""); }
    }

    inline void to_json(json & j, const BrowserLabel & x) {
        switch (x) {
            case BrowserLabel::OFF: j = "off"; break;
            case BrowserLabel::ON: j = "on"; break;
            case BrowserLabel::ACTIVE: j = "active"; break;
            case BrowserLabel::ALL: j = "all"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"BrowserLabel\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, BrowserRequestType & x) {
        if (j == "browserRequest") x = BrowserRequestType::BROWSER_REQUEST;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"BrowserRequestType\""); }
    }

    inline void to_json(json & j, const BrowserRequestType & x) {
        switch (x) {
            case BrowserRequestType::BROWSER_REQUEST: j = "browserRequest"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"BrowserRequestType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, BrowserCamera & x) {
        if (j == "free") x = BrowserCamera::FREE;
        else if (j == "asking") x = BrowserCamera::ASKING;
        else if (j == "held") x = BrowserCamera::HELD;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"BrowserCamera\""); }
    }

    inline void to_json(json & j, const BrowserCamera & x) {
        switch (x) {
            case BrowserCamera::FREE: j = "free"; break;
            case BrowserCamera::ASKING: j = "asking"; break;
            case BrowserCamera::HELD: j = "held"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"BrowserCamera\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, BrowserStatusType & x) {
        if (j == "browserStatus") x = BrowserStatusType::BROWSER_STATUS;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"BrowserStatusType\""); }
    }

    inline void to_json(json & j, const BrowserStatusType & x) {
        switch (x) {
            case BrowserStatusType::BROWSER_STATUS: j = "browserStatus"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"BrowserStatusType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, DeckRequestType & x) {
        if (j == "deckRequest") x = DeckRequestType::DECK_REQUEST;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"DeckRequestType\""); }
    }

    inline void to_json(json & j, const DeckRequestType & x) {
        switch (x) {
            case DeckRequestType::DECK_REQUEST: j = "deckRequest"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"DeckRequestType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, DeckLabelLook & x) {
        if (j == "auto") x = DeckLabelLook::AUTO;
        else if (j == "day") x = DeckLabelLook::DAY;
        else if (j == "night") x = DeckLabelLook::NIGHT;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"DeckLabelLook\""); }
    }

    inline void to_json(json & j, const DeckLabelLook & x) {
        switch (x) {
            case DeckLabelLook::AUTO: j = "auto"; break;
            case DeckLabelLook::DAY: j = "day"; break;
            case DeckLabelLook::NIGHT: j = "night"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"DeckLabelLook\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, DeckStatusType & x) {
        if (j == "deckStatus") x = DeckStatusType::DECK_STATUS;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"DeckStatusType\""); }
    }

    inline void to_json(json & j, const DeckStatusType & x) {
        switch (x) {
            case DeckStatusType::DECK_STATUS: j = "deckStatus"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"DeckStatusType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, UiTheme & x) {
        if (j == "system") x = UiTheme::SYSTEM;
        else if (j == "light") x = UiTheme::LIGHT;
        else if (j == "dark") x = UiTheme::DARK;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"UiTheme\""); }
    }

    inline void to_json(json & j, const UiTheme & x) {
        switch (x) {
            case UiTheme::SYSTEM: j = "system"; break;
            case UiTheme::LIGHT: j = "light"; break;
            case UiTheme::DARK: j = "dark"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"UiTheme\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, UiRequestType & x) {
        if (j == "uiRequest") x = UiRequestType::UI_REQUEST;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"UiRequestType\""); }
    }

    inline void to_json(json & j, const UiRequestType & x) {
        switch (x) {
            case UiRequestType::UI_REQUEST: j = "uiRequest"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"UiRequestType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, UiSim & x) {
        if (j == "msfs") x = UiSim::MSFS;
        else if (j == "xplane") x = UiSim::XPLANE;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"UiSim\""); }
    }

    inline void to_json(json & j, const UiSim & x) {
        switch (x) {
            case UiSim::MSFS: j = "msfs"; break;
            case UiSim::XPLANE: j = "xplane"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"UiSim\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, UiStateType & x) {
        if (j == "uiState") x = UiStateType::UI_STATE;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"UiStateType\""); }
    }

    inline void to_json(json & j, const UiStateType & x) {
        switch (x) {
            case UiStateType::UI_STATE: j = "uiState"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"UiStateType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, UiLogType & x) {
        if (j == "uiLog") x = UiLogType::UI_LOG;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"UiLogType\""); }
    }

    inline void to_json(json & j, const UiLogType & x) {
        switch (x) {
            case UiLogType::UI_LOG: j = "uiLog"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"UiLogType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, PhoneHelloType & x) {
        if (j == "phoneHello") x = PhoneHelloType::PHONE_HELLO;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"PhoneHelloType\""); }
    }

    inline void to_json(json & j, const PhoneHelloType & x) {
        switch (x) {
            case PhoneHelloType::PHONE_HELLO: j = "phoneHello"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"PhoneHelloType\": " + std::to_string(static_cast<int>(x)));
        }
    }

    inline void from_json(const json & j, PhoneWelcomeType & x) {
        if (j == "phoneWelcome") x = PhoneWelcomeType::PHONE_WELCOME;
        else { throw std::runtime_error("Cannot deserialize to enumeration \"PhoneWelcomeType\""); }
    }

    inline void to_json(json & j, const PhoneWelcomeType & x) {
        switch (x) {
            case PhoneWelcomeType::PHONE_WELCOME: j = "phoneWelcome"; break;
            default: throw std::runtime_error("Unexpected value in enumeration \"PhoneWelcomeType\": " + std::to_string(static_cast<int>(x)));
        }
    }
}
}

// Generated by https://quicktype.io
