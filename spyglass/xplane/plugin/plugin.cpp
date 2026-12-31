// Spyglass's X-Plane 12 plugin (ADR 0008 rule 5): the rig, X-Plane's camera and TCAS traffic, and
// the intent link on UDP 127.0.0.1:52702 (ADR 0011). Everything it decides is in PluginCore; this
// file only adapts XPLM and UDP to it. Logs go to X-Plane's Log.txt, prefixed "[Spyglass]".
#include <XPLMCamera.h>
#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMGraphics.h>
#include <XPLMProcessing.h>
#include <XPLMScenery.h>
#include <XPLMUtilities.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "label_drawer.h"
#include "spyglass/link/link.h"
#include "spyglass/sim/keys.h"
#include "spyglass/sim/report.h"
#include "spyglass/udp/loopback.h"
#include "spyglass/xplane/plugin_core.h"

using namespace spyglass;

namespace {

constexpr unsigned short kPort = 52702;
constexpr int kIdLen = 8;  // flight_id and icao_type: 7 characters and a 0 byte per slot

void log(const std::string& line) { XPLMDebugString(("[Spyglass] " + line + "\n").c_str()); }

XPLMDataRef gModeS, gFlightId, gX, gY, gZ;
// Missing before X-Plane 12: traffic is then framed at rig::kDefaultSpanM, and aimed at without
// leading towards the nose.
XPLMDataRef gIcaoType, gPsi;
XPLMDataRef gFieldOfView;
bool gFieldOfViewLogged = false;
// What the labels are placed with: X-Plane's 3-D matrices, its picture in 2-D drawing coordinates and in
// pixels, and whether it is in VR, which 2-D drawing isn't for.
XPLMDataRef gWorldMatrix, gProjectionMatrix, gWindowWidth, gWindowHeight, gViewport, gVr;

// The terrain under each aircraft, asked of X-Plane once a second: TCAS has `weight_on_wheels`, but the
// library most VATSIM traffic comes through, XPMP2, leaves it empty.
class Heights {
  public:
    void start() { probe_ = XPLMCreateProbe(xplm_ProbeY); }
    void stop() {
        if (probe_) XPLMDestroyProbe(probe_);
        probe_ = nullptr;
    }

    void addTo(std::vector<xplane::TcasAircraft>& aircraft, xplane::Clock::time_point now) {
        if (now - probedAt_ >= std::chrono::seconds(1)) {
            probedAt_ = now;
            groundM_.clear();
        }
        for (xplane::TcasAircraft& a : aircraft) {
            if (!groundM_.contains(a.modeS)) groundM_[a.modeS] = terrainUnder(a.position);
            if (const auto& ground = groundM_[a.modeS]) a.aboveGroundM = a.position.altM - *ground;
        }
    }

  private:
    std::optional<double> terrainUnder(const rig::GeoPoint& p) const {
        if (!probe_) return std::nullopt;
        double x = 0, y = 0, z = 0;
        XPLMWorldToLocal(p.latDeg, p.lonDeg, p.altM, &x, &y, &z);
        XPLMProbeInfo_t hit{};
        hit.structSize = sizeof hit;
        if (XPLMProbeTerrainXYZ(probe_, static_cast<float>(x), static_cast<float>(y), static_cast<float>(z),
                                &hit) != xplm_ProbeHitTerrain)
            return std::nullopt;
        rig::GeoPoint ground{};
        XPLMLocalToWorld(hit.locationX, hit.locationY, hit.locationZ, &ground.latDeg, &ground.lonDeg,
                         &ground.altM);
        return ground.altM;
    }

    XPLMProbeRef probe_ = nullptr;
    xplane::Clock::time_point probedAt_{};
    // By Mode S id; nothing where X-Plane has no terrain.
    std::map<std::uint32_t, std::optional<double>> groundM_;
};

Heights gHeights;

// TCAS targets as the rig's traffic port. Slot 0 is the user's own aircraft; a slot is in use when
// its Mode S id is non-zero (X-Plane spike findings X2, X3).
class TcasTraffic final : public rig::Traffic {
  public:
    std::optional<rig::GeoPoint> position(const rig::Callsign& callsign) override {
        const auto i = slotOf(callsign);
        if (!i) return std::nullopt;
        float x = 0, y = 0, z = 0;
        XPLMGetDatavf(gX, &x, *i, 1);
        XPLMGetDatavf(gY, &y, *i, 1);
        XPLMGetDatavf(gZ, &z, *i, 1);
        rig::GeoPoint p{};
        XPLMLocalToWorld(x, y, z, &p.latDeg, &p.lonDeg, &p.altM);
        std::optional<double> heading;
        if (gPsi) {
            float psi = 0;
            XPLMGetDatavf(gPsi, &psi, *i, 1);
            heading = psi;
        }
        return xplane::aimPoint(p, heading, airframeOf(*i).spanM);
    }

    rig::Airframe airframe(const rig::Callsign& callsign) override {
        const auto i = slotOf(callsign);
        return i ? airframeOf(*i) : rig::Airframe{};
    }

    // Every aircraft but the user's own.
    static std::vector<xplane::TcasAircraft> all() {
        const std::vector<int> modeS = modeSIds();
        const auto n = modeS.size();
        const auto floats = [n](XPLMDataRef ref) {
            std::vector<float> v(n);
            if (ref) XPLMGetDatavf(ref, v.data(), 0, static_cast<int>(n));
            return v;
        };
        const auto text = [n](XPLMDataRef ref) {
            std::vector<char> v(n * kIdLen);
            if (ref) XPLMGetDatab(ref, v.data(), 0, static_cast<int>(v.size()));
            return v;
        };
        const auto x = floats(gX), y = floats(gY), z = floats(gZ), psi = floats(gPsi);
        const auto ids = text(gFlightId), types = text(gIcaoType);
        const auto slotText = [](const std::vector<char>& v, std::size_t slot) {
            const char* at = v.data() + slot * kIdLen;
            return std::string(at, strnlen(at, kIdLen));
        };
        std::vector<xplane::TcasAircraft> aircraft;
        for (std::size_t i = 1; i < n; ++i) {
            if (modeS[i] == 0) continue;
            rig::GeoPoint p{};
            XPLMLocalToWorld(x[i], y[i], z[i], &p.latDeg, &p.lonDeg, &p.altM);
            aircraft.push_back({.modeS = static_cast<std::uint32_t>(modeS[i]),
                                .flightId = slotText(ids, i),
                                .icaoType = slotText(types, i),
                                .position = p,
                                .headingDeg = gPsi ? std::optional<double>(psi[i]) : std::nullopt});
        }
        return aircraft;
    }

  private:
    static std::vector<int> modeSIds() {
        const int n = XPLMGetDatavi(gModeS, nullptr, 0, 0);
        std::vector<int> modeS(static_cast<std::size_t>(n));
        XPLMGetDatavi(gModeS, modeS.data(), 0, n);
        return modeS;
    }

    static std::optional<int> slotOf(const rig::Callsign& callsign) {
        const std::vector<int> modeS = modeSIds();
        const int n = static_cast<int>(modeS.size());
        for (int i = 1; i < n; ++i) {
            if (modeS[static_cast<std::size_t>(i)] == 0) continue;
            char id[kIdLen + 1] = {};
            XPLMGetDatab(gFlightId, id, i * kIdLen, kIdLen);
            if (xplane::flightIdMatches(id, callsign)) return i;
        }
        return std::nullopt;
    }

    static rig::Airframe airframeOf(int slot) {
        if (!gIcaoType) return {};
        char type[kIdLen + 1] = {};
        XPLMGetDatab(gIcaoType, type, slot * kIdLen, kIdLen);
        return xplane::tcasAirframe(type);
    }
};

TcasTraffic gTraffic;
std::optional<xplane::PluginCore> gCore;
udp::Loopback gSocket;
std::optional<udp::Peer> gApp;
XPLMFlightLoopID gLoop = nullptr;
xplane::LabelDrawer gLabels(log);
bool gDrawing = false;
xplane::Clock::time_point gLastReport{};

xplane::Local worldToLocal(rig::GeoPoint p) {
    xplane::Local l{};
    XPLMWorldToLocal(p.latDeg, p.lonDeg, p.altM, &l.x, &l.y, &l.z);
    return l;
}

protocol::View xplaneView() {
    XPLMCameraPosition_t now;
    XPLMReadCameraPosition(&now);
    rig::GeoPoint p{};
    XPLMLocalToWorld(now.x, now.y, now.z, &p.latDeg, &p.lonDeg, &p.altM);
    // X-Plane's heading and pitch are in its local frame; the app's are at the camera.
    const rig::Aim aim = xplane::worldAim(p, {now.heading, now.pitch}, worldToLocal);
    return sim::wireView(p, aim.headingDeg, aim.pitchDeg, now.zoom);
}

void sendToApp(const std::string& datagram) {
    if (const auto failed = gSocket.send(datagram, *gApp))
        log("[XPL-SEND] sendto failed: " + std::to_string(failed->error));
}

void sendReport() {
    if (!gApp) return;
    gLastReport = xplane::Clock::now();
    sendToApp(link::encode(gCore->report(xplaneView())));
}

// X-Plane's view width, for auto-zoom; MSFS's if X-Plane's field of view can't be read, logged once.
double viewWidthPerRange() {
    const double fovDeg = gFieldOfView ? XPLMGetDataf(gFieldOfView) : 0;
    if (const auto width = xplane::viewWidthPerRange(fovDeg)) return *width;
    if (!gFieldOfViewLogged)
        log("[XPL-FOV] X-Plane's field of view (" + std::to_string(fovDeg) +
            " degrees) can't be used: auto-zoom frames as for MSFS");
    gFieldOfViewLogged = true;
    return rig::kViewWidthPerRange;
}

// Draws the labels in X-Plane's 2-D picture, under its windows.
int onDraw(XPLMDrawingPhase, int, void*) {
    const int width = XPLMGetDatai(gWindowWidth), height = XPLMGetDatai(gWindowHeight);
    if (width <= 0 || height <= 0 || (gVr && XPLMGetDatai(gVr) != 0)) return 1;
    // Left, bottom, right and top, in pixels: more than the width where the user interface is scaled up.
    std::array<int, 4> viewport{};
    if (gViewport) XPLMGetDatavi(gViewport, viewport.data(), 0, 4);
    label::Pixels picture{viewport[2] - viewport[0], viewport[3] - viewport[1]};
    if (picture.x <= 0 || picture.y <= 0) picture = {width, height};
    xplane::Screen screen{.world = {}, .projection = {}, .picture = picture};
    XPLMGetDatavf(gWorldMatrix, screen.world.data(), 0, 16);
    XPLMGetDatavf(gProjectionMatrix, screen.projection.data(), 0, 16);
    gLabels.draw(gCore->labels(screen, worldToLocal, xplane::Clock::now()),
                 {.height = static_cast<float>(height),
                  .pixels = static_cast<float>(picture.x) / static_cast<float>(width)});
    return 1;
}

// Draws while there are labels, and no longer: a drawing callback costs X-Plane time each frame.
void drawWhile(bool wanted) {
    if (wanted == gDrawing) return;
    if (wanted)
        XPLMRegisterDrawCallback(onDraw, xplm_Phase_Window, 1, nullptr);
    else
        XPLMUnregisterDrawCallback(onDraw, xplm_Phase_Window, 1, nullptr);
    gDrawing = wanted;
}

int cameraControl(XPLMCameraPosition_t* pos, int losingControl, void*) {
    if (losingControl || !pos) {
        // After our own release the core no longer holds, and this isn't a loss.
        if (gCore->holding()) {
            gCore->lost();
            log("[XPL-LOST] X-Plane took the camera back: the view changed");
            sendReport();
        }
        return 0;
    }
    const auto now = xplane::Clock::now();
    if (gCore->trafficWanted()) {
        auto aircraft = TcasTraffic::all();
        if (gCore->nearbyWanted()) gHeights.addTo(aircraft, now);
        gCore->traffic(aircraft, now);
    }
    const xplane::Pose pose = gCore->frame(now, viewWidthPerRange());
    const xplane::Local at = worldToLocal(pose.camera);
    const rig::Aim aim = xplane::localAim(pose.camera, pose.aim, worldToLocal);
    pos->x = static_cast<float>(at.x);
    pos->y = static_cast<float>(at.y);
    pos->z = static_cast<float>(at.z);
    pos->heading = static_cast<float>(aim.headingDeg);
    pos->pitch = static_cast<float>(aim.pitchDeg);
    pos->roll = 0;
    pos->zoom = static_cast<float>(pose.zoom);
    return 1;
}

void make(std::optional<xplane::CameraCall> call) {
    if (!call) return;
    if (*call == xplane::CameraCall::Take) {
        XPLMControlCamera(xplm_ControlCameraUntilViewChanges, cameraControl, nullptr);
        log("[XPL-TAKE] camera taken");
    } else {
        XPLMDontControlCamera();
        log("[XPL-RELEASE] camera released");
    }
}

void receive() {
    for (;;) {
        const auto received = gSocket.receive(link::kMaxDatagram);
        if (std::holds_alternative<udp::Empty>(received)) return;
        if (std::holds_alternative<udp::TooLarge>(received)) {
            log(std::string(link::errorId(link::ParseError::TooLarge)) + " dropped a datagram: over " +
                std::to_string(link::kMaxDatagram) + " bytes");
            continue;
        }
        if (const auto* failed = std::get_if<udp::Failed>(&received)) {
            log("[XPL-RECV] recvfrom failed: " + std::to_string(failed->error));
            return;
        }
        const auto& [text, from] = std::get<udp::Datagram>(received);
        const auto parsed = link::parseToXplane(text);
        if (const auto* e = std::get_if<link::LinkError>(&parsed)) {
            log(std::string(link::errorId(e->error)) + " dropped a datagram: " + e->detail);
            // Answer anyway, so the app sees this plugin's version and can tell the user (ADR 0011).
            if (e->error == link::ParseError::Version) {
                gApp = from;
                sendReport();
            }
            continue;
        }
        gApp = from;
        const auto& message = std::get<link::ToXplane>(parsed);
        if (const auto* labels = std::get_if<protocol::XplaneLabels>(&message)) {
            gCore->received(*labels);
            continue;
        }
        make(gCore->received(std::get<protocol::Intent>(message), xplaneView(), xplane::Clock::now()));
        sendReport();
    }
}

float onFlightLoop(float, float, int, void*) {
    receive();
    const auto now = xplane::Clock::now();
    if (const auto call = gCore->tick(now)) {
        log("[XPL-APPGONE] no intent from Spyglass for 3 s: letting go of the camera");
        make(call);
    }
    drawWhile(gCore->labelsShown());
    if (now - gLastReport >= gCore->reportEvery()) sendReport();
    if (gApp)
        if (const auto nearby = gCore->nearbyReport(now)) sendToApp(link::encode(*nearby));
    return -1.0f;  // every frame
}

bool openSocket() {
    if (const auto failed = gSocket.open(kPort)) {
        log("[XPL-BIND] can't listen on 127.0.0.1:" + std::to_string(kPort) + ": " +
            std::to_string(failed->error));
        return false;
    }
    log("listening on udp 127.0.0.1:" + std::to_string(kPort));
    return true;
}

// Spyglass's look and zoom keys, the same as MSFS's: Ctrl with an arrow or Page Up/Down (ADR 0012
// rule 6). Sniffed after X-Plane's windows, so a key typed into one is left alone. A key X-Plane
// repeats while held comes back as another press, which the core's counter slows. Returns 0 to keep
// the key from X-Plane, 1 to pass it on; a release always passes, as X-Plane may have seen the press.
int onKey(char, XPLMKeyFlags flags, char virtualKey, void*) {
    const auto key = xplane::sniffed(static_cast<unsigned char>(virtualKey), flags);
    if (!key) return 1;
    if (!key->down) {
        gCore->keyUp(key->key);
        return 1;
    }
    return gCore->keyDown(key->key, xplane::Clock::now()) ? 0 : 1;
}

}  // namespace

PLUGIN_API int XPluginStart(char* name, char* sig, char* desc) {
    std::strcpy(name, "Spyglass");
    std::strcpy(sig, "spyglass.xplane");
    std::strcpy(desc, "Points the camera at the aircraft selected in Spyglass.");
    gModeS = XPLMFindDataRef("sim/cockpit2/tcas/targets/modeS_id");
    gFlightId = XPLMFindDataRef("sim/cockpit2/tcas/targets/flight_id");
    gX = XPLMFindDataRef("sim/cockpit2/tcas/targets/position/x");
    gY = XPLMFindDataRef("sim/cockpit2/tcas/targets/position/y");
    gZ = XPLMFindDataRef("sim/cockpit2/tcas/targets/position/z");
    if (!gModeS || !gFlightId || !gX || !gY || !gZ) {
        log("[XPL-DATAREF] a TCAS target dataref is missing");
        return 0;
    }
    gIcaoType = XPLMFindDataRef("sim/cockpit2/tcas/targets/icao_type");
    if (!gIcaoType) log("[XPL-NO-TYPE] TCAS has no aircraft types: auto-zoom frames all traffic as 40 m");
    gFieldOfView = XPLMFindDataRef("sim/graphics/view/field_of_view_deg");
    gWorldMatrix = XPLMFindDataRef("sim/graphics/view/world_matrix");
    gProjectionMatrix = XPLMFindDataRef("sim/graphics/view/projection_matrix_3d");
    gWindowWidth = XPLMFindDataRef("sim/graphics/view/window_width");
    gWindowHeight = XPLMFindDataRef("sim/graphics/view/window_height");
    gViewport = XPLMFindDataRef("sim/graphics/view/viewport");
    gVr = XPLMFindDataRef("sim/graphics/VR/enabled");
    gPsi = XPLMFindDataRef("sim/cockpit2/tcas/targets/position/psi");
    if (!gPsi) log("[XPL-NO-HEADING] TCAS has no headings: the camera aims at each aircraft's position");
    gCore.emplace(gTraffic);
    log("started");
    return 1;
}

PLUGIN_API int XPluginEnable() {
    if (!openSocket()) return 0;
    XPLMCreateFlightLoop_t loop{sizeof(XPLMCreateFlightLoop_t), xplm_FlightLoop_Phase_AfterFlightModel,
                                onFlightLoop, nullptr};
    gLoop = XPLMCreateFlightLoop(&loop);
    XPLMScheduleFlightLoop(gLoop, -1.0f, 1);
    if (!XPLMRegisterKeySniffer(onKey, 0, nullptr))
        log("[XPL-NO-KEYS] X-Plane refused the key sniffer: the look and zoom keys won't work");
    const bool viewKnown = gWorldMatrix && gProjectionMatrix && gWindowWidth && gWindowHeight;
    gCore->drawsLabels(viewKnown && gLabels.start());
    gHeights.start();
    log("enabled");
    return 1;
}

PLUGIN_API void XPluginDisable() {
    make(gCore->disable());
    drawWhile(false);
    gLabels.stop();
    XPLMUnregisterKeySniffer(onKey, 0, nullptr);
    if (gLoop) XPLMDestroyFlightLoop(gLoop);
    gLoop = nullptr;
    gHeights.stop();
    gSocket.close();
    gApp.reset();
    log("disabled");
}

PLUGIN_API void XPluginStop() { log("stopped"); }

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int, void*) {}
