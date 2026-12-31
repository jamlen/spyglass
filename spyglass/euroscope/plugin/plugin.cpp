// Spyglass's EuroScope plugin (ADR 0013): `.spyglass` commands and Ctrl+click become requests to the
// app on UDP 127.0.0.1:52703, the app's answers are shown in the Spyglass message tab, and the held camera
// and its saved views are drawn on the radar screen, where Ctrl+click on a view loads it. Everything it
// decides is in PluginCore; this file only adapts the EuroScope SDK, the mouse hook and Winsock to it. Log:
// %LOCALAPPDATA%\Spyglass\euroscope.log. winsock2.h must come before windows.h. "Ctrl+click" in the
// comments means a click with the key `.spyglass click` sets.
// clang-format off
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
// clang-format on

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "EuroScopePlugIn.h"
#include "spyglass/euroscope/plugin_core.h"
#include "spyglass/link/link.h"
#include "start_app.h"

namespace ES = EuroScopePlugIn;
using namespace spyglass;

namespace {

constexpr unsigned short kAppPort = 52703;
constexpr const char* kName = "Spyglass";
// How often the socket is read and the snapshot sent, on EuroScope's thread.
constexpr UINT kPumpEveryMs = 100;
// The hidden window the RDF plugin makes, which the Audio for VATSIM client finds by its class to tell it who
// transmits, and the mark on those messages (ADR 0023 rule 9).
constexpr const wchar_t* kRdfWindowClass = L"RDFHiddenWindowClass";
constexpr ULONG_PTR kRdfMessage = 666;
// How often it looks whether RDF is loaded.
constexpr std::chrono::seconds kLookForRdfEvery{1};

// The path of the plugin's own file `name`, in %LOCALAPPDATA%\Spyglass.
std::string dataPath(const char* name) {
    const char* base = std::getenv("LOCALAPPDATA");
    const std::string dir = std::string(base ? base : ".") + "\\Spyglass";
    CreateDirectoryA(dir.c_str(), nullptr);
    return dir + "\\" + name;
}

void log(const std::string& line) {
    static const std::string path = dataPath("euroscope.log");
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (FILE* f = std::fopen(path.c_str(), "a")) {
        std::fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d.%03d  %s\n", t.wYear, t.wMonth, t.wDay, t.wHour,
                     t.wMinute, t.wSecond, t.wMilliseconds, line.c_str());
        std::fclose(f);
    }
}

// The `radar` setting, kept between sessions in euroscope.ini (ADR 0013 rule 10). On until it is turned off.
bool loadDrawsOnRadar() {
    return GetPrivateProfileIntA("radar", "draw", 1, dataPath("euroscope.ini").c_str()) != 0;
}

// Whether it could be written.
bool saveDrawsOnRadar(bool on) {
    return WritePrivateProfileStringA("radar", "draw", on ? "1" : "0", dataPath("euroscope.ini").c_str()) !=
           0;
}

// The `click` setting, kept as `radar` is (ADR 0013 rule 12). Ctrl until another is chosen.
console::ClickKey loadClickKey() {
    char name[16];
    GetPrivateProfileStringA("click", "key", "Ctrl", name, sizeof name, dataPath("euroscope.ini").c_str());
    if (const auto key = console::clickKeyNamed(name)) return *key;
    log(std::string("[ESP-CLICK-KEY] euroscope.ini has an unknown click key, using Ctrl: ") + name);
    return console::ClickKey::Ctrl;
}

// Whether it could be written.
bool saveClickKey(console::ClickKey key) {
    return WritePrivateProfileStringA("click", "key", console::nameOf(key).c_str(),
                                      dataPath("euroscope.ini").c_str()) != 0;
}

int virtualKey(console::ClickKey key) {
    switch (key) {
        case console::ClickKey::Ctrl:
            return VK_CONTROL;
        case console::ClickKey::Alt:
            return VK_MENU;
        case console::ClickKey::Shift:
            return VK_SHIFT;
    }
    throw std::invalid_argument("[ESP-CLICK-KEY] unknown click key");
}

std::int64_t epochMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

class SpyglassPlugIn;
SpyglassPlugIn* gPlugIn = nullptr;  // for the hook and timer, which get no context pointer
LRESULT CALLBACK mouseHook(int code, WPARAM message, LPARAM info);
LRESULT CALLBACK sentMessageHook(int code, WPARAM fromThisThread, LPARAM info);
void CALLBACK pumpTimer(HWND, UINT, UINT_PTR, DWORD);

// Runs `body`, logging what it throws under `id`: nothing may escape into EuroScope.
template <class F>
void guarded(const char* id, F&& body) {
    try {
        body();
    } catch (const std::exception& e) {
        log(std::string(id) + " " + e.what());
    } catch (...) {
        log(std::string(id) + " unknown exception");
    }
}

// Draws the held camera: a ring where it is, and a line the way it looks. Its refreshes are also the quick
// polls that read a Ctrl+click's aircraft.
class Screen final : public ES::CRadarScreen {
  public:
    explicit Screen(SpyglassPlugIn& plugIn) : plugIn_(plugIn) {}
    void OnRefresh(HDC hdc, int phase) override;
    void OnAsrContentToBeClosed() override;
    // A press, not the click, so it is known before the release's poll reads the Ctrl+click.
    void OnButtonDownScreenObject(int type, const char* id, POINT pt, RECT area, int button) override;

  private:
    // The aircraft whose symbol is nearest `pt`, if one is close enough to be what was clicked.
    std::optional<std::string> aircraftAt(POINT pt);
    void drawCamera(HDC hdc);
    void drawViews(HDC hdc);
    // The pixel `lengthPx` from `from` towards `toward`.
    static POINT towards(POINT from, POINT toward, double lengthPx);
    POINT pixel(double latDeg, double lonDeg);

    SpyglassPlugIn& plugIn_;
};

class SpyglassPlugIn : public ES::CPlugIn {
  public:
    SpyglassPlugIn()
        : CPlugIn(ES::COMPATIBILITY_CODE, kName, SPYGLASS_VERSION, SPYGLASS_AUTHOR, SPYGLASS_COPYRIGHT_ANSI),
          core_(epochMs(), loadDrawsOnRadar(), loadClickKey(), GetCurrentProcessId()),
          savedDrawsOnRadar_(core_.drawsOnRadar()),
          savedClickKey_(core_.clickKey()) {
        gPlugIn = this;
        log("[ESP-LOAD] loaded, version " SPYGLASS_VERSION);
        // Opens the plugin's own message tab, which EuroScope makes only for a first message.
        say("plugin " SPYGLASS_VERSION " loaded: " + clickName() +
            " an aircraft to follow it; .spyglass for commands");
        if (!core_.drawsOnRadar())
            say("the camera isn't drawn on the radar screen: .spyglass radar on shows it");
        openSocket();
        hook_ = SetWindowsHookExW(WH_MOUSE, mouseHook, nullptr, GetCurrentThreadId());
        if (hook_ == nullptr) {
            log("[ESP-NO-HOOK] SetWindowsHookEx failed, error " + std::to_string(GetLastError()));
            say(clickName() + " can't be seen: .spyglass commands still work");
        }
        sentHook_ = SetWindowsHookExW(WH_CALLWNDPROC, sentMessageHook, nullptr, GetCurrentThreadId());
        if (sentHook_ == nullptr)
            log("[ESP-NO-RDF-HOOK] SetWindowsHookEx failed, error " + std::to_string(GetLastError()));
        timer_ = SetTimer(nullptr, 0, kPumpEveryMs, pumpTimer);
        if (timer_ == 0) log("[ESP-NO-TIMER] SetTimer failed, error " + std::to_string(GetLastError()));
    }

    ~SpyglassPlugIn() override {
        if (timer_ != 0) KillTimer(nullptr, timer_);
        if (hook_ != nullptr && !UnhookWindowsHookEx(hook_))
            log("[ESP-UNHOOK] UnhookWindowsHookEx failed, error " + std::to_string(GetLastError()));
        if (sentHook_ != nullptr && !UnhookWindowsHookEx(sentHook_))
            log("[ESP-RDF-UNHOOK] UnhookWindowsHookEx failed, error " + std::to_string(GetLastError()));
        if (socket_ != INVALID_SOCKET) closesocket(socket_);
        if (wsa_) WSACleanup();
        gPlugIn = nullptr;
        log("[ESP-UNLOAD] unloaded");
    }

    ES::CRadarScreen* OnRadarScreenCreated(const char*, bool, bool, bool, bool) override {
        return new Screen(*this);
    }

    bool OnCompileCommand(const char* line) override {
        bool ours = false;
        guarded("[ESP-COMMAND]", [&] {
            const auto lines = core_.command(line, euroscope::Clock::now());
            if (!lines) return;
            ours = true;
            log(std::string("[ESP-TYPED] ") + line);
            for (const auto& l : *lines) say(l);
            keepSettings();
            pump();
        });
        return ours;
    }

    // A line typed in the Spyglass tab arrives as a private chat to the tab's name (spike finding P12).
    void OnCompilePrivateChat(const char* from, const char* to, const char* message) override {
        if (to == nullptr || std::string(to) != kName || message == nullptr) return;
        guarded("[ESP-TAB]", [&] {
            log(std::string("[ESP-TAB] from ") + (from ? from : "?") + ": " + message);
            for (const auto& l : core_.typedInTab(message, euroscope::Clock::now())) say(l);
            keepSettings();
            pump();
        });
    }

    void OnTimer(int) override {
        guarded("[ESP-TIMER]", [&] { poll(); });
    }

    // Reads the selection; a Ctrl+click is read on the first poll after its release (spike P11).
    void poll() {
        const std::optional<std::string> now = selected();
        if (now != lastSelected_) log("[ESP-SELECT] " + now.value_or("none"));
        lastSelected_ = now;
        for (const auto& l : core_.selected(now)) say(l);
        pump();
    }

    // The left button went down. GetKeyState gives the click key as it was when the click was queued, so a
    // quick Ctrl+click counts.
    void leftPressed() {
        const bool held = (GetKeyState(virtualKey(core_.clickKey())) & 0x8000) != 0;
        if (held) log("[ESP-CLICK] " + clickName() + " pressed, selection " + lastSelected_.value_or("none"));
        keyClick_ = held;
        core_.leftPressed(held);
    }

    void leftReleased() {
        if (keyClick_) log("[ESP-CLICK] " + clickName() + " released");
        keyClick_ = false;
        core_.leftReleased();
    }

    // The voice client told RDF that `callsigns` transmit now. The next pump sends it.
    void transmitting(std::string_view callsigns) {
        if (!heardClient_) log("[ESP-RDF] the voice client tells RDF who transmits");
        heardClient_ = true;
        core_.transmitting(callsigns);
    }

    // The pump timer fired: logs how long EuroScope held its thread if the gap was a stall, then pumps.
    void timerTicked() {
        if (const auto gap = stalls_.tick(euroscope::Clock::now())) {
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(*gap).count();
            log("[ESP-STALL] EuroScope was busy for " + std::to_string(ms) + " ms: nothing reached Spyglass");
        }
        pump();
    }

    std::optional<euroscope::CameraMark> cameraMark() const {
        return core_.cameraMark(euroscope::Clock::now());
    }

    std::vector<euroscope::ViewMark> viewMarks() const { return core_.viewMarks(euroscope::Clock::now()); }

    void clickedOnView(const std::string& icao, const std::string& name) {
        log("[ESP-VIEW-CLICK] on " + icao + " " + name);
        core_.clickedOnView(icao, name);
    }

    void clickedOnAircraft(const std::string& callsign) {
        log("[ESP-VIEW-CLICK] on a view, with " + callsign + " under it");
        core_.clickedOnAircraft(callsign);
    }

    // Where EuroScope has `callsign`, if it shows it.
    std::optional<ES::CPosition> positionOf(const std::string& callsign) {
        ES::CRadarTarget target = RadarTargetSelect(callsign.c_str());
        if (!target.IsValid()) return std::nullopt;
        return target.GetPosition().GetPosition();
    }

    // Reads the app's statuses and sends the snapshot when due.
    void pump() {
        if (socket_ == INVALID_SOCKET) return;
        const auto now = euroscope::Clock::now();
        receive(now);
        for (const auto& l : core_.tick(now)) say(l);
        // An app of another version is running, though its statuses can't be read.
        if (core_.startApp(now) && !versionShown_) startApp();
        core_.flightPlan(followedPlan());
        lookForRdf(now);
        if (const auto request = core_.outgoing(now)) send(*request);
    }

  private:
    // What a click that picks an aircraft is called, such as "Ctrl+click".
    std::string clickName() const { return console::nameOf(core_.clickKey()) + "+click"; }

    // Writes the settings a command changed, for the next session.
    void keepSettings() {
        keepRadarSetting();
        keepClickKey();
    }

    void keepClickKey() {
        if (core_.clickKey() == savedClickKey_) return;
        savedClickKey_ = core_.clickKey();
        if (saveClickKey(savedClickKey_)) return;
        log("[ESP-CLICK-SAVE] can't write euroscope.ini, error " + std::to_string(GetLastError()));
        say("[ESP-CLICK-SAVE] can't keep the click setting: it lasts until EuroScope closes");
    }

    // Without the hook nothing would be heard, so RDF then counts as not loaded.
    void lookForRdf(euroscope::Clock::time_point now) {
        if (sentHook_ == nullptr || (lookedForRdfAt_ && now - *lookedForRdfAt_ < kLookForRdfEvery)) return;
        lookedForRdfAt_ = now;
        // Another EuroScope's RDF has a window of the same class.
        HWND window = nullptr;
        do window = FindWindowExW(nullptr, window, kRdfWindowClass, nullptr);
        while (window != nullptr && GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId());
        const bool loaded = window != nullptr;
        if (loaded != rdfLoaded_) log(loaded ? "[ESP-RDF] RDF is loaded" : "[ESP-RDF] RDF has gone");
        rdfLoaded_ = loaded;
        core_.rdfLoaded(loaded);
    }

    void keepRadarSetting() {
        if (core_.drawsOnRadar() == savedDrawsOnRadar_) return;
        savedDrawsOnRadar_ = core_.drawsOnRadar();
        if (saveDrawsOnRadar(savedDrawsOnRadar_)) return;
        log("[ESP-RADAR-SAVE] can't write euroscope.ini, error " + std::to_string(GetLastError()));
        say("[ESP-RADAR-SAVE] can't keep the radar setting: it lasts until EuroScope closes");
    }

    // Starts the Spyglass the installer put on this PC (ADR 0013 rule 9).
    void startApp() {
        const auto result = euroscope::startInstalledApp();
        if (std::holds_alternative<euroscope::Started>(result)) {
            say("Spyglass wasn't running: starting it");
        } else if (const auto* failed = std::get_if<euroscope::StartFailed>(&result)) {
            log("[ESP-START] can't start " + failed->path + ", error " + std::to_string(failed->error));
            say("[ESP-START] can't start Spyglass: start it from the Start menu");
        } else {
            say("Spyglass isn't running: start spyglass.exe");
        }
    }

    void say(const std::string& line) {
        DisplayUserMessage(kName, kName, line.c_str(), true, true, false, false, false);
        log("[ESP-SAID] " + line);
    }

    // The flight plan of the aircraft Spyglass follows.
    std::optional<euroscope::FlightPlan> followedPlan() {
        if (!core_.following()) return std::nullopt;
        ES::CFlightPlan plan = FlightPlanSelect(core_.following()->c_str());
        if (!plan.IsValid()) return std::nullopt;
        const ES::CFlightPlanData data = plan.GetFlightPlanData();
        const auto text = [](const char* s) { return std::string(s ? s : ""); };
        return euroscope::FlightPlan{text(data.GetOrigin()), text(data.GetDestination()),
                                     text(data.GetAircraftFPType()), std::string(1, data.GetAircraftWtc())};
    }

    std::optional<std::string> selected() {
        ES::CRadarTarget target = RadarTargetSelectASEL();
        if (target.IsValid()) return std::string(target.GetCallsign());
        // A target can lose its radar return but stay selected by its flight plan (spike P9).
        ES::CFlightPlan plan = FlightPlanSelectASEL();
        if (plan.IsValid()) return std::string(plan.GetCallsign());
        return std::nullopt;
    }

    void openSocket() {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            log("[ESP-WSA] WSAStartup failed");
            say("[ESP-WSA] can't use the network: see %LOCALAPPDATA%\\Spyglass\\euroscope.log");
            return;
        }
        wsa_ = true;
        socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        u_long nonBlocking = 1;
        if (socket_ == INVALID_SOCKET ||
            bind(socket_, reinterpret_cast<sockaddr*>(&local), sizeof local) != 0 ||
            ioctlsocket(socket_, FIONBIO, &nonBlocking) != 0) {
            log("[ESP-BIND] can't open a UDP socket: " + std::to_string(WSAGetLastError()));
            say("[ESP-BIND] can't open a UDP socket: see %LOCALAPPDATA%\\Spyglass\\euroscope.log");
            if (socket_ != INVALID_SOCKET) closesocket(socket_);
            socket_ = INVALID_SOCKET;
            return;
        }
        app_.sin_family = AF_INET;
        app_.sin_port = htons(kAppPort);
        app_.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    }

    void send(const protocol::EsRequest& request) {
        const std::string datagram = link::encode(request);
        if (sendto(socket_, datagram.data(), static_cast<int>(datagram.size()), 0,
                   reinterpret_cast<const sockaddr*>(&app_), sizeof app_) == SOCKET_ERROR)
            log("[ESP-SEND] sendto failed: " + std::to_string(WSAGetLastError()));
    }

    void receive(euroscope::Clock::time_point now) {
        char buf[link::kMaxDatagram + 1];
        for (;;) {
            sockaddr_in from{};
            int fromLen = sizeof from;
            const int n = recvfrom(socket_, buf, sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (n == SOCKET_ERROR) {
                const int err = WSAGetLastError();
                if (err == WSAEMSGSIZE) {
                    log(std::string(link::errorId(link::ParseError::TooLarge)) +
                        " dropped a datagram from the app");
                    continue;
                }
                // WSAECONNRESET: nothing listens on the app's port (Spyglass not running).
                if (err != WSAEWOULDBLOCK && err != WSAECONNRESET)
                    log("[ESP-RECV] recvfrom failed: " + std::to_string(err));
                return;
            }
            if (from.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) continue;  // ADR 0002 rule 1
            auto parsed = link::parseEsStatus(std::string_view(buf, static_cast<std::size_t>(n)));
            if (const auto* status = std::get_if<protocol::EsStatus>(&parsed)) {
                for (const auto& l : core_.received(*status, now)) say(l);
                continue;
            }
            const auto& e = std::get<link::LinkError>(parsed);
            log(std::string(link::errorId(e.error)) + " dropped a datagram from the app: " + e.detail);
            if (e.error == link::ParseError::Version && !versionShown_) {
                versionShown_ = true;
                say("Spyglass speaks another protocol version (" + e.detail +
                    "): install the plugin that came with your Spyglass");
            }
        }
    }

    euroscope::PluginCore core_;
    bool savedDrawsOnRadar_;
    console::ClickKey savedClickKey_;
    euroscope::StallWatch stalls_;
    std::optional<std::string> lastSelected_;
    bool keyClick_ = false;
    bool wsa_ = false;
    bool versionShown_ = false;
    SOCKET socket_ = INVALID_SOCKET;
    sockaddr_in app_{};
    HHOOK hook_ = nullptr;
    HHOOK sentHook_ = nullptr;
    bool rdfLoaded_ = false;
    bool heardClient_ = false;
    std::optional<euroscope::Clock::time_point> lookedForRdfAt_;
    UINT_PTR timer_ = 0;
};

// The camera's colour on the radar screen: amber, apart from EuroScope's own symbols.
constexpr COLORREF kCameraColour = RGB(255, 170, 0);
// The ring's radius, and the length of the heading line when no aircraft is followed, in pixels.
constexpr int kRingPx = 5;
constexpr double kHeadingLinePx = 40;
// Saved views: grey-blue, and the one the camera is at green, bigger and filled.
constexpr COLORREF kViewColour = RGB(150, 180, 200);
constexpr COLORREF kActiveViewColour = RGB(60, 230, 120);
constexpr int kViewPx = 3;
constexpr int kActiveViewPx = 5;
constexpr double kViewLinePx = 18;
// A saved view's mark, square and label, as EuroScope reports a press on it. The id is "ICAO name".
constexpr int kViewObject = 1;
// How near an aircraft's symbol a press must be to be on the aircraft, which wins over a view.
constexpr double kAircraftHitPx = 8;

void Screen::OnRefresh(HDC hdc, int phase) {
    if (phase == ES::REFRESH_PHASE_BEFORE_TAGS) {
        guarded("[ESP-DRAW-VIEWS]", [&] { drawViews(hdc); });
        guarded("[ESP-DRAW]", [&] { drawCamera(hdc); });
    }
    if (phase != ES::REFRESH_PHASE_AFTER_LISTS) return;
    guarded("[ESP-REFRESH]", [&] { plugIn_.poll(); });
}

POINT Screen::pixel(double latDeg, double lonDeg) {
    ES::CPosition at;
    at.m_Latitude = latDeg;
    at.m_Longitude = lonDeg;
    return ConvertCoordFromPositionToPixel(at);
}

POINT Screen::towards(POINT from, POINT toward, double lengthPx) {
    const double dx = toward.x - from.x;
    const double dy = toward.y - from.y;
    const double length = std::hypot(dx, dy);
    if (length == 0) return from;
    return {from.x + static_cast<LONG>(std::lround(dx / length * lengthPx)),
            from.y + static_cast<LONG>(std::lround(dy / length * lengthPx))};
}

void Screen::drawViews(HDC hdc) {
    const auto marks = plugIn_.viewMarks();
    if (marks.empty()) return;
    const int oldMode = SetBkMode(hdc, TRANSPARENT);
    const COLORREF oldText = GetTextColor(hdc);
    for (const auto& mark : marks) {
        const COLORREF colour = mark.active ? kActiveViewColour : kViewColour;
        const int size = mark.active ? kActiveViewPx : kViewPx;
        const POINT at = pixel(mark.latDeg, mark.lonDeg);
        const POINT end = towards(at, pixel(mark.aheadLatDeg, mark.aheadLonDeg), kViewLinePx);
        HPEN pen = CreatePen(PS_SOLID, mark.active ? 2 : 1, colour);
        HBRUSH brush = mark.active ? CreateSolidBrush(colour) : nullptr;
        HGDIOBJ oldPen = SelectObject(hdc, pen);
        HGDIOBJ oldBrush =
            SelectObject(hdc, brush ? static_cast<HGDIOBJ>(brush) : GetStockObject(NULL_BRUSH));
        Rectangle(hdc, at.x - size, at.y - size, at.x + size + 1, at.y + size + 1);
        MoveToEx(hdc, at.x, at.y, nullptr);
        LineTo(hdc, end.x, end.y);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
        if (brush) DeleteObject(brush);
        SetTextColor(hdc, colour);
        const std::string label = mark.active ? mark.label + " (camera here)" : mark.label;
        const POINT text{at.x + size + 4, at.y - size - 12};
        TextOutA(hdc, text.x, text.y, label.c_str(), static_cast<int>(label.size()));
        SIZE extent{};
        GetTextExtentPoint32A(hdc, label.c_str(), static_cast<int>(label.size()), &extent);
        const RECT area{at.x - size - 2, std::min(at.y - size - 2, text.y), text.x + extent.cx,
                        std::max(at.y + size + 3, text.y + extent.cy)};
        AddScreenObject(kViewObject, (mark.icao + " " + mark.name).c_str(), area, false, "");
    }
    SetTextColor(hdc, oldText);
    SetBkMode(hdc, oldMode);
}

void Screen::drawCamera(HDC hdc) {
    const auto mark = plugIn_.cameraMark();
    if (!mark) return;
    const POINT at = pixel(mark->latDeg, mark->lonDeg);
    // Following an aircraft EuroScope shows, the line runs to it; otherwise a short way along the heading.
    POINT end = pixel(mark->aheadLatDeg, mark->aheadLonDeg);
    const auto aircraft = mark->following ? plugIn_.positionOf(*mark->following) : std::nullopt;
    if (aircraft) {
        end = ConvertCoordFromPositionToPixel(*aircraft);
    } else {
        end = towards(at, end, kHeadingLinePx);
    }
    HPEN pen = CreatePen(aircraft ? PS_DOT : PS_SOLID, 1, kCameraColour);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Ellipse(hdc, at.x - kRingPx, at.y - kRingPx, at.x + kRingPx + 1, at.y + kRingPx + 1);
    MoveToEx(hdc, at.x, at.y, nullptr);
    LineTo(hdc, end.x, end.y);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

std::optional<std::string> Screen::aircraftAt(POINT pt) {
    std::optional<std::string> nearest;
    double nearestPx = kAircraftHitPx;
    for (ES::CRadarTarget t = plugIn_.RadarTargetSelectFirst(); t.IsValid();
         t = plugIn_.RadarTargetSelectNext(t)) {
        const POINT at = ConvertCoordFromPositionToPixel(t.GetPosition().GetPosition());
        const double px = std::hypot(at.x - pt.x, at.y - pt.y);
        if (px > nearestPx) continue;
        nearestPx = px;
        nearest = t.GetCallsign();
    }
    return nearest;
}

void Screen::OnButtonDownScreenObject(int type, const char* id, POINT pt, RECT, int button) {
    if (type != kViewObject || button != ES::BUTTON_LEFT || id == nullptr) return;
    guarded("[ESP-VIEW-PRESS]", [&] {
        if (const auto aircraft = aircraftAt(pt)) return plugIn_.clickedOnAircraft(*aircraft);
        const std::string key(id);
        const auto space = key.find(' ');
        if (space == std::string::npos) return log("[ESP-VIEW-ID] not \"ICAO name\": " + key);
        plugIn_.clickedOnView(key.substr(0, space), key.substr(space + 1));
    });
}

void Screen::OnAsrContentToBeClosed() { delete this; }

LRESULT CALLBACK mouseHook(int code, WPARAM message, LPARAM info) {
    if (code == HC_ACTION && gPlugIn != nullptr) {
        guarded("[ESP-HOOK]", [&] {
            if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)
                gPlugIn->leftPressed();
            else if (message == WM_LBUTTONUP)
                gPlugIn->leftReleased();
        });
    }
    return CallNextHookEx(nullptr, code, message, info);
}

// Sees every message sent to a window of EuroScope's thread before the window does, and changes none.
LRESULT CALLBACK sentMessageHook(int code, WPARAM fromThisThread, LPARAM info) {
    const auto* sent = reinterpret_cast<const CWPSTRUCT*>(info);
    if (code == HC_ACTION && gPlugIn != nullptr && sent->message == WM_COPYDATA && sent->lParam != 0) {
        guarded("[ESP-RDF-HOOK]", [&] {
            wchar_t name[64] = L"";
            GetClassNameW(sent->hwnd, name, static_cast<int>(std::size(name)));
            const auto* data = reinterpret_cast<const COPYDATASTRUCT*>(sent->lParam);
            if (std::wstring_view(name) != kRdfWindowClass || data->dwData != kRdfMessage) return;
            const auto* text = static_cast<const char*>(data->lpData);
            // Up to the text's terminating zero, or all of it if it has none.
            const std::string_view all(text, text != nullptr ? data->cbData : 0);
            gPlugIn->transmitting(all.substr(0, all.find('\0')));
        });
    }
    return CallNextHookEx(nullptr, code, fromThisThread, info);
}

void CALLBACK pumpTimer(HWND, UINT, UINT_PTR, DWORD) {
    if (gPlugIn != nullptr) guarded("[ESP-PUMP]", [] { gPlugIn->timerTicked(); });
}

SpyglassPlugIn* gInstance = nullptr;

}  // namespace

void __declspec(dllexport) EuroScopePlugInInit(ES::CPlugIn** ppPlugInInstance) {
    gInstance = new SpyglassPlugIn();
    *ppPlugInInstance = gInstance;
}

void __declspec(dllexport) EuroScopePlugInExit() {
    delete gInstance;
    gInstance = nullptr;
}
