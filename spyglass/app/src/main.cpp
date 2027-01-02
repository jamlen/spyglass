// Spyglass (ADR 0007, ADR 0008): the console, the controller, SimConnect for MSFS, the intent link
// to the X-Plane plugin on UDP 127.0.0.1:52702 (ADR 0011), and the EuroScope plugin's requests on
// 127.0.0.1:52703 (ADR 0013), the browser extension's WebSocket on 127.0.0.1:52701
// (ADR 0014), and the Stream Deck plugins' on 127.0.0.1:52704
// and 52705 (ADR 0022). While `phone` is on, it serves phones and tablets on TCP 52706 (ADR 0024). While
// `voice` is on, it listens to TrackAudio's on 127.0.0.1:49080 (ADR 0023). It turns ChasePlane off through
// its WebSocket on 127.0.0.1:8652 while it has MSFS's camera (ADR 0025). The composition root: everything it
// wires is in the core libraries. The log, spyglass.log, and the named views (issue #44), positions.json, are
// in dataDir().
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/spdlog.h>
#ifdef _WIN32
// windows.h must come before mmsystem.h.
// clang-format off
#include <windows.h>
#include <mmsystem.h>
#include <shlobj.h>
// clang-format on
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "process.h"
#include "spyglass/app/arguments.h"
#include "spyglass/app/controller.h"
#include "spyglass/app/euroscope_watch.h"
#include "spyglass/app/loop_gaps.h"
#include "spyglass/app/phone_server.h"
#include "spyglass/app/share_views.h"
#include "spyglass/app/ui_link.h"
#include "spyglass/app/window_switch.h"
#include "spyglass/chaseplane/switch.h"
#include "spyglass/console/parse.h"
#include "spyglass/link/link.h"
#include "spyglass/msfs/simconnect_link.h"
#include "spyglass/overlay/overlay.h"
#include "spyglass/page.h"
#include "spyglass/store/setting_file.h"
#include "spyglass/store/view_file.h"
#include "spyglass/trackaudio/endpoint.h"
#include "spyglass/trackaudio/message.h"
#include "spyglass/udp/loopback.h"
#include "spyglass/vatsim/download.h"
#include "spyglass/vatsim/plans.h"
#include "spyglass/websocket/link.h"
#include "spyglass/window/window.h"
#include "stop_request.h"
#include "web_socket_server.h"

using namespace spyglass;

namespace {

constexpr unsigned short kPluginPort = 52702;
constexpr unsigned short kEuroScopePort = 52703;  // ADR 0013
// Short enough to answer each of MSFS's frames (about 16-33 ms) with a pose.
constexpr auto kLoopEvery = std::chrono::milliseconds(2);
// MSFS only runs on Windows, so elsewhere Spyglass waits for X-Plane.
#ifdef _WIN32
constexpr sim::Sim kIdleSim = sim::Sim::Msfs;
#else
constexpr sim::Sim kIdleSim = sim::Sim::XPlane;
#endif
constexpr auto kSaveRetry = std::chrono::seconds(5);
constexpr auto kMeasuresEvery = std::chrono::minutes(1);

// Lines typed at the console, handed from the reader thread to the main loop.
class Typed {
  public:
    void push(std::string line) {
        std::lock_guard lock(mutex_);
        lines_.push_back(std::move(line));
    }

    std::optional<std::string> pop() {
        std::lock_guard lock(mutex_);
        if (lines_.empty()) return std::nullopt;
        std::string line = std::move(lines_.front());
        lines_.pop_front();
        return line;
    }

  private:
    std::mutex mutex_;
    std::deque<std::string> lines_;
};

std::filesystem::path folderIn(const char* variable) {
    const char* value = std::getenv(variable);
    return value ? value : "";
}

// Where the platform keeps an app's own files for one user.
std::filesystem::path dataDir() {
#if defined(_WIN32)
    return folderIn("LOCALAPPDATA") / "Spyglass";
#elif defined(__APPLE__)
    return folderIn("HOME") / "Library/Application Support/Spyglass";
#else
    const auto data = folderIn("XDG_DATA_HOME");
    return (data.is_absolute() ? data : folderIn("HOME") / ".local/share") / "spyglass";
#endif
}

// Where `position export` puts its zip files: the user's Downloads folder, else their home.
std::filesystem::path downloadsDir() {
#ifdef _WIN32
    PWSTR found = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &found);
    const std::filesystem::path downloads = SUCCEEDED(result) ? found : L"";
    CoTaskMemFree(found);
    return downloads.empty() ? folderIn("USERPROFILE") : downloads;
#else
    const auto home = folderIn("HOME");
    std::error_code ec;
    return std::filesystem::is_directory(home / "Downloads", ec) ? home / "Downloads" : home;
#endif
}

// Has Windows' console show our text as the UTF-8 it is, and puts its code page back after: the console may
// be a shell's that outlives Spyglass. Mac and Linux terminals need nothing.
class Utf8Output {
  public:
#ifdef _WIN32
    Utf8Output() : before_(GetConsoleOutputCP()) { SetConsoleOutputCP(CP_UTF8); }
    ~Utf8Output() {
        if (before_) SetConsoleOutputCP(before_);
    }

  private:
    UINT before_;

  public:
#else
    Utf8Output() {}
#endif
    Utf8Output(const Utf8Output&) = delete;
    Utf8Output& operator=(const Utf8Output&) = delete;
};

// The next line typed, in UTF-8. False at the end of the input.
bool readTyped(std::string& line) {
#ifdef _WIN32
    // Windows' console gives std::cin its text in an old code page, which loses letters from a dropped
    // file's path.
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(input, &mode)) {
        std::wstring wide;
        while (!wide.ends_with(L'\n')) {
            wchar_t part[1024];
            DWORD got = 0;
            if (!ReadConsoleW(input, part, 1024, &got, nullptr) || got == 0) return false;
            wide.append(part, got);
        }
        if (wide.starts_with(L'\x1A')) return false;  // Ctrl+Z
        while (wide.ends_with(L'\n') || wide.ends_with(L'\r')) wide.pop_back();
        const int length = static_cast<int>(wide.size());
        const int size = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0, nullptr, nullptr);
        line.assign(static_cast<std::size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, line.data(), size, nullptr, nullptr);
        return true;
    }
#endif
    return static_cast<bool>(std::getline(std::cin, line));
}

std::shared_ptr<spdlog::logger> openLog() {
    const std::filesystem::path dir = dataDir();
    std::filesystem::create_directories(dir);
    auto log = spdlog::rotating_logger_mt("spyglass", (dir / "spyglass.log").string(), 1024 * 1024, 3);
    log->flush_on(spdlog::level::info);
    return log;
}

// A line that starts with an error id, such as [APP-RESTORE], is an error and is logged as one.
// People send the log with a fault report, so `secret`, if there is one, is left out of it.
void print(const std::vector<std::string>& lines, const std::optional<std::string>& secret,
           spdlog::logger& log) {
    for (const auto& line : lines) {
        std::cout << line << std::endl;
        std::string kept = line;
        if (const auto at = secret ? line.find(*secret) : std::string::npos; at != std::string::npos)
            kept.replace(at, secret->size(), "(a code)");
        if (line.starts_with('['))
            log.error("[APP-SAID] {}", kept);
        else
            log.info("[APP-SAID] {}", kept);
    }
}

// A UDP socket on loopback, bound to `port` (0: any).
class Udp {
  public:
    Udp(unsigned short port, spdlog::logger& log) : log_(log) {
        if (const auto failed = socket_.open(port))
            throw std::runtime_error("[APP-BIND] can't open a UDP socket on port " + std::to_string(port) +
                                     ": " + std::to_string(failed->error));
    }

    void send(const std::string& datagram, udp::Peer to) {
        if (const auto failed = socket_.send(datagram, to))
            log_.error("[APP-SEND] sendto port {} failed: {}", to.port, failed->error);
    }

    // Reads every waiting datagram and hands each to `take(text, from)`, which parses it as `T` and logs
    // a bad one with `who`. A version mismatch is also put in `notices`, once.
    template <class T>
    void drain(link::Parsed<T> (*parse)(std::string_view), const char* who, std::vector<std::string>& notices,
               const std::function<void(T, udp::Peer)>& take) {
        for (;;) {
            const auto received = socket_.receive(link::kMaxDatagram);
            if (std::holds_alternative<udp::Empty>(received)) return;
            if (std::holds_alternative<udp::TooLarge>(received)) {
                log_.error("{} dropped a datagram from the {}: over {} bytes",
                           link::errorId(link::ParseError::TooLarge), who, link::kMaxDatagram);
                continue;
            }
            if (const auto* failed = std::get_if<udp::Failed>(&received)) {
                log_.error("[APP-RECV] recvfrom failed: {}", failed->error);
                return;
            }
            const auto& datagram = std::get<udp::Datagram>(received);
            auto parsed = parse(datagram.text);
            if (auto* message = std::get_if<T>(&parsed)) {
                take(std::move(*message), datagram.from);
                continue;
            }
            const auto& e = std::get<link::LinkError>(parsed);
            log_.error("{} dropped a datagram from the {}: {}", link::errorId(e.error), who, e.detail);
            if (e.error == link::ParseError::Version && !versionShown_) {
                versionShown_ = true;
                notices.push_back(std::string("the ") + who + " speaks another protocol version (" +
                                  e.detail + "): install the plugin that came with this Spyglass");
            }
        }
    }

  private:
    spdlog::logger& log_;
    udp::Loopback socket_;
    bool versionShown_ = false;
};

// Raises Windows' timer resolution to 1 ms while alive, so the loop's 2 ms sleep isn't a 15.6 ms tick.
// Mac and Linux need nothing.
class TimerResolution {
  public:
#ifdef _WIN32
    TimerResolution() : raised_(timeBeginPeriod(1) == TIMERR_NOERROR) {
        // Windows 11 stops honouring that for a program whose windows are all minimised or covered, as
        // Spyglass's are behind a full-screen sim, unless told not to. Older versions refuse, and needn't
        // be told.
        PROCESS_POWER_THROTTLING_STATE never{};
        never.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        never.ControlMask =
            PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION | PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &never, sizeof(never));
    }
    ~TimerResolution() {
        if (raised_) timeEndPeriod(1);
    }
#else
    TimerResolution() : raised_(true) {}
#endif
    TimerResolution(const TimerResolution&) = delete;
    TimerResolution& operator=(const TimerResolution&) = delete;
    bool raised() const { return raised_; }

  private:
    bool raised_;
};

double milliseconds(app::Clock::duration time) {
    return std::chrono::duration<double, std::milli>(time).count();
}

// What the camera's loop shares with the main thread, which runs Spyglass's window while there is one.
struct Shared {
    // Hears of each round of the loop.
    app::LoopGaps gaps;
    app::UiLink ui;
    app::WindowSwitch window;
};

// The camera's loop, until the user quits, or every EuroScope has closed if one started Spyglass.
int run(const std::shared_ptr<spdlog::logger>& log, bool turnWindowOn, std::optional<std::uint32_t> startedBy,
        Shared& shared, window::Window& window) {
    app::PhoneServer phones(window::kPage, [] { return static_cast<std::uint32_t>(std::random_device{}()); });
    const auto say = [&](const std::string& line) {
        const auto at = app::UiLink::WallClock::now();
        shared.ui.say(line, at);
        phones.say(line, at, app::Clock::now());
    };
    const auto show = [&](const std::vector<std::string>& lines, spdlog::logger& to) {
        if (lines.empty()) return;
        print(lines, phones.status(app::Clock::now()).code, to);
        for (const auto& line : lines) say(line);
    };
    if (!app::watchForStop()) log->error("[APP-STOP-WATCH] closing the window will end Spyglass on the spot");
    Udp xplane(0, *log);
    constexpr udp::Peer xplanePlugin{kPluginPort};
    Udp euroScope(kEuroScopePort, *log);
    app::EuroScopeWatch euroScopes(startedBy,
                                   [&log](std::uint32_t id) { return app::watchProcess(id, *log); });
    app::WebSocketServer browser(*log, app::kBrowserExtension);
    struct DeckLink {
        app::DeckKind kind;
        const app::Client& client;
        app::WebSocketServer server;
        bool versionShown = false;
    };
    std::array<DeckLink, 2> decks{{{app::DeckKind::StreamDeck, app::kStreamDeck, {*log, app::kStreamDeck}},
                                   {app::DeckKind::StreamDock, app::kStreamDock, {*log, app::kStreamDock}}}};
    websocket::Link trackAudio(trackaudio::kPort, trackaudio::kPath);
    websocket::Link chasePlane(chaseplane::kPort, chaseplane::kPath);
    chaseplane::Switch chasePlaneSwitch;
    // The latest intent for MSFS, until it is sent.
    std::optional<protocol::Intent> forMsfs;
    bool msfsWanted = false;
    msfs::SimConnectLink msfsLink(*log);
    overlay::Overlay overlay(*log, dataDir() / "logos");
    const TimerResolution timer;
    const Utf8Output utf8;
    const auto downloads = downloadsDir();
    if (!timer.raised())
        log->warn("[APP-TIMER] timeBeginPeriod(1) failed: poses will be late on some frames");
    // Milliseconds since the epoch: each run's acquire ids are new to the plugin (ADR 0011).
    const auto runStart = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::system_clock::now().time_since_epoch())
                              .count();
    app::Controller controller(session::Range::standard(), runStart, kIdleSim);
    const auto viewPath = dataDir() / "positions.json";
    const store::ViewFile viewFile(viewPath);
    bool saveFailureShown = false;
    const store::SettingFile labelFile(dataDir() / "label-style.txt");
    if (const auto kept = labelFile.load()) controller.restoreLabels(*kept);
    std::string savedLabels = controller.labelSettings();
    const store::SettingFile uiFile(dataDir() / "ui.txt");
    if (const auto kept = uiFile.load()) controller.restoreUi(*kept);
    std::string savedUi = controller.uiSetting();
    if (turnWindowOn) controller.restoreUi("on");
    const store::SettingFile mapFile(dataDir() / "map.txt");
    if (const auto kept = mapFile.load()) controller.restoreMap(*kept);
    std::string savedMap = controller.mapSettings();
    const store::SettingFile themeFile(dataDir() / "theme.txt");
    if (const auto kept = themeFile.load()) controller.restoreTheme(*kept);
    std::string savedTheme = controller.themeSetting();
    const store::SettingFile phoneFile(dataDir() / "phone.txt");
    if (const auto kept = phoneFile.load()) phones.restore(*kept);
    std::string savedPhones = phones.setting();
    controller.usePhones(phones);
    phones.start();
    std::optional<std::pair<sim::Sim, bool>> labelInPicture;
    vatsim::Lookup plans;
    vatsim::Download download;
    bool browserVersionShown = false;
    // A failed save (the file locked by a virus scan, say) is tried again, but not every loop.
    app::Clock::time_point saveRetryAt{};

    Typed typed;
    std::thread([&typed] {
        std::string line;
        while (readTyped(line)) typed.push(line);
        typed.push("quit");  // stdin closed
    }).detach();

    say("Spyglass started");
    std::cout << "Spyglass for MSFS and X-Plane. Type help for the commands." << std::endl;
    std::cout << "To add views someone shared, drop their zip file here and press Enter." << std::endl;
    if (!browser.failure().empty()) show({browser.failure()}, *log);
    for (const DeckLink& deck : decks)
        if (!deck.server.failure().empty()) show({deck.server.failure()}, *log);
    const auto saved = viewFile.load();
    if (const auto* views = std::get_if<protocol::SavedViews>(&saved)) show(controller.load(*views), *log);
    // A file that can't be read is never written over: it may hold views the user wants back.
    const bool canSave = !std::holds_alternative<store::StoreError>(saved);
    if (!canSave) {
        log->error("[APP-VIEW-LOAD] {}", std::get<store::StoreError>(saved).detail);
        const auto shownPath = viewPath.u8string();
        show({"couldn't read the saved views in " + std::string(shownPath.begin(), shownPath.end()) +
              ": views and settings saved now last until Spyglass exits. Fix or remove the file, then "
              "restart"},
             *log);
    }
    app::LoopGaps minuteGaps;
    auto measuresAt = app::Clock::now() + kMeasuresEvery;
    for (;;) {
        const auto now = app::Clock::now();
        shared.gaps.round(now);
        minuteGaps.round(now);
        if (now >= measuresAt) {
            measuresAt = now + kMeasuresEvery;
            log->info("[APP-LOOP] longest wait {:.1f} ms", milliseconds(minuteGaps.take()));
        }
        while (auto line = typed.pop()) {
            log->info("[APP-TYPED] {}", *line);
            say("> " + *line);
            const auto parsed = console::parse(*line);
            if (const auto* usage = std::get_if<console::Usage>(&parsed)) show({usage->message}, *log);
            if (const auto* command = std::get_if<console::Command>(&parsed))
                show(app::carryOut(controller, *command, now, downloads), *log);
        }
        if (app::stopRequested() && !controller.quitting())
            show(controller.command(console::Quit{}, now), *log);
        std::vector<std::string> notices;
        controller.windowShown(shared.ui.shown(), phones.shown());
        const auto carryOutFrom = [&](app::UiFrom from, const std::string& message) {
            const auto parsed = link::parseUiRequest(message);
            if (const auto* bad = std::get_if<link::LinkError>(&parsed)) {
                log->error("{} dropped a message from the {}: {}", link::errorId(bad->error),
                           from == app::UiFrom::Window ? "window" : "phone", bad->detail);
                return;
            }
            show(controller.received(std::get<protocol::UiRequest>(parsed), now, from), *log);
        };
        for (const auto& message : shared.ui.requests()) carryOutFrom(app::UiFrom::Window, message);
        for (const auto& message : phones.requests()) carryOutFrom(app::UiFrom::Phone, message);
        show(controller.phoneFailed(now), *log);
        if (const auto why = shared.window.failure()) show(controller.uiFailed(*why), *log);
        if (shared.window.want(controller.uiWanted())) window.poke();
        msfsLink.poll(now);
        if (const auto report = msfsLink.report(now)) {
            auto lines = controller.received(sim::Sim::Msfs, *report, now);
            notices.insert(notices.end(), lines.begin(), lines.end());
        }
        xplane.drain<link::FromXplane>(
            link::parseFromXplane, "X-Plane plugin", notices, [&](link::FromXplane message, udp::Peer) {
                if (const auto* nearby = std::get_if<protocol::XplaneNearby>(&message))
                    return controller.received(*nearby);
                auto lines = controller.received(std::get<protocol::XplaneState>(message), now);
                notices.insert(notices.end(), lines.begin(), lines.end());
            });
        euroScope.drain<protocol::EsRequest>(
            link::parseEsRequest, "EuroScope plugin", notices,
            [&](protocol::EsRequest request, udp::Peer from) {
                if (request.processId) euroScopes.heard(static_cast<std::uint32_t>(*request.processId));
                auto lines = controller.received(request, now, from.port);
                notices.insert(notices.end(), lines.begin(), lines.end());
            });
        if (euroScopes.allClosed() && !app::stopRequested()) {
            notices.push_back("EuroScope has closed, so Spyglass closes too");
            app::requestStop();
        }
        const auto fromBrowser = browser.poll(now);
        for (const auto& message : fromBrowser.messages) {
            const auto parsed = link::parseFromBrowser(message);
            if (const auto* bad = std::get_if<link::LinkError>(&parsed)) {
                log->error("{} dropped a message from the browser extension: {}", link::errorId(bad->error),
                           bad->detail);
                if (bad->error == link::ParseError::Version && !browserVersionShown) {
                    browserVersionShown = true;
                    notices.push_back("the browser extension speaks another protocol version (" +
                                      bad->detail + "): load the extension that came with this Spyglass");
                }
                continue;
            }
            auto lines = std::visit([&](const auto& m) { return controller.received(m, now); },
                                    std::get<link::FromBrowser>(parsed));
            notices.insert(notices.end(), lines.begin(), lines.end());
        }
        if (fromBrowser.closed) {
            auto lines = controller.browserClosed();
            notices.insert(notices.end(), lines.begin(), lines.end());
        }
        for (DeckLink& deck : decks) {
            const auto fromDeck = deck.server.poll(now);
            for (const auto& message : fromDeck.messages) {
                const auto parsed = link::parseDeckRequest(message);
                if (const auto* bad = std::get_if<link::LinkError>(&parsed)) {
                    log->error("{} dropped a message from the {}: {}", link::errorId(bad->error),
                               deck.client.name, bad->detail);
                    if (bad->error == link::ParseError::Version && !deck.versionShown) {
                        deck.versionShown = true;
                        notices.push_back("the " + deck.client.name + " speaks another protocol version (" +
                                          bad->detail + "): install the plugin that came with this Spyglass");
                    }
                    continue;
                }
                auto lines = controller.received(std::get<protocol::DeckRequest>(parsed), now, deck.kind);
                notices.insert(notices.end(), lines.begin(), lines.end());
            }
            if (fromDeck.closed) controller.deckClosed(deck.kind);
        }
        const auto voices = trackAudio.poll(controller.voiceWanted(), now);
        if (!voices.failure.empty()) log->error("[VOICE-LINK] {}", voices.failure);
        const auto voiceLines = controller.trackAudio(trackAudio.connected());
        notices.insert(notices.end(), voiceLines.begin(), voiceLines.end());
        for (const auto& message : voices.messages) {
            const auto parsed = trackaudio::parse(message);
            if (const auto* bad = std::get_if<trackaudio::Bad>(&parsed))
                log->error("[VOICE-MESSAGE] dropped a message from TrackAudio: {}", bad->detail);
            if (const auto* transmission = std::get_if<session::Transmission>(&parsed))
                controller.received(*transmission, now);
        }
        const auto ticked = controller.tick(now);
        notices.insert(notices.end(), ticked.begin(), ticked.end());
        show(notices, *log);
        if (const auto intent = controller.outgoing(now)) {
            xplane.send(link::encode(controller.intentFor(sim::Sim::XPlane, *intent)), xplanePlugin);
            forMsfs = controller.intentFor(sim::Sim::Msfs, *intent);
            msfsWanted = forMsfs->hold;
        }
        const auto fromChasePlane =
            chasePlane.poll(controller.activeSim() == sim::Sim::Msfs || chasePlaneSwitch.owes(), now);
        if (!fromChasePlane.failure.empty()) log->error("[CHASEPLANE-LINK] {}", fromChasePlane.failure);
        const auto chased =
            chasePlaneSwitch.step(msfsWanted, chasePlane.connected(), fromChasePlane.messages, now);
        for (const auto& message : chased.send) chasePlane.send(message);
        for (const auto& error : chased.errors) log->error("{}", error);
        show(chased.lines, *log);
        // MSFS is asked for the camera only once ChasePlane is off.
        if (forMsfs && chasePlaneSwitch.ready()) {
            msfsLink.send(*forMsfs);
            forMsfs.reset();
        }
        for (const auto plugin : controller.euroScopes())
            if (const auto status = controller.esStatus(now, plugin))
                euroScope.send(link::encode(*status), udp::Peer{plugin});
        if (auto got = download.finished()) {
            if (const auto* failure = std::get_if<vatsim::Failure>(&*got))
                log->error("[VATSIM-GET] {}", failure->detail);
            else
                log->info("[VATSIM-GOT] {} flight plans", std::get<vatsim::Plans>(*got).size());
            plans.downloaded(std::move(*got), now);
        }
        if (const auto callsign = controller.planWanted()) {
            controller.planAnswered(*callsign, plans.answer(*callsign, now));
        }
        const auto planOf = [&](const std::string& callsign) { return plans.find(callsign); };
        const auto tags = controller.tags(planOf);
        const auto radar = controller.radarTags(planOf);
        if (!tags.empty() || std::ranges::any_of(radar, [](const auto& t) { return !t.followed; }) ||
            controller.routesWanted())
            plans.wantNear(now);
        if (plans.due(now)) download.start();
        // In MSFS's own picture when its label panel is open, so a stream of MSFS has it; otherwise over the
        // sim, in a window of Spyglass's.
        const auto label = controller.label();
        const bool msfs = controller.activeSim() == sim::Sim::Msfs;
        const auto clock = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        const bool night = controller.labelsNight(clock);
        const auto nearbyNm = msfs ? controller.nearbyNm() : std::nullopt;
        msfsLink.wantNeighbours(msfs && controller.neighboursWanted(),
                                nearbyNm ? std::optional(*nearbyNm * 1852) : std::nullopt);
        msfsLink.wantPanel(msfs && controller.labelsWanted(), now);
        const bool inPicture =
            controller.labelsRadar()
                ? msfsLink.showLabels(msfs ? radar : std::vector<label::RadarTag>{}, night, now)
                : msfsLink.showLabels(msfs ? label : std::nullopt, msfs ? tags : std::vector<label::Tag>{},
                                      night, now);
        // Until MSFS has had time to open the panel, no other window for it.
        const bool opening = msfs && msfsLink.panelOpening(now);
        const bool xplaneDraws = controller.xplaneDrawsLabels();
        if (const auto labels = controller.xplaneLabels(planOf, night, now))
            xplane.send(link::encode(*labels), xplanePlugin);
        const bool ownWindow = !(msfs && inPicture) && !opening && !xplaneDraws;
        if (controller.labelsRadar())
            overlay.show(ownWindow ? radar : std::vector<label::RadarTag>{}, night, controller.activeSim(),
                         now);
        else
            overlay.show(ownWindow ? label : std::nullopt, ownWindow ? tags : std::vector<label::Tag>{},
                         night, controller.activeSim(), now);
        const std::pair where{controller.activeSim(), msfs ? inPicture : xplaneDraws};
        if ((label || !tags.empty() || !radar.empty()) && !opening && labelInPicture != where) {
            labelInPicture = where;
            const std::string name = msfs ? "MSFS" : "X-Plane";
            const std::string how = msfs ? "open \"Spyglass label\" from MSFS's toolbar"
                                         : "install the X-Plane plugin that came with this Spyglass and "
                                           "restart X-Plane";
            show({where.second ? "labels: in " + name + "'s picture"
                               : "labels: in Spyglass's own window over " + name + ", which a stream of " +
                                     name + " leaves out; " + how + " to have them in the picture"},
                 *log);
        }
        show(controller.labelsMissing(), *log);
        if (const auto status = controller.browserStatus(now)) browser.send(link::encode(*status));
        if (const auto status = controller.deckStatus(now))
            for (DeckLink& deck : decks) deck.server.send(link::encode(*status));
        if (const auto state = controller.uiState(now, planOf)) {
            shared.ui.send(*state);
            if (phones.shown()) phones.send(*state);
        }
        if (const auto views = controller.viewsToSave(); views && canSave && now >= saveRetryAt) {
            if (const auto error = viewFile.save(*views)) {
                log->error("[APP-VIEW-SAVE] {}", error->detail);
                if (!saveFailureShown) show({"couldn't save the views for next time: see the log"}, *log);
                saveFailureShown = true;
                saveRetryAt = now + kSaveRetry;
            } else {
                controller.viewsSaved();
            }
        }
        if (const auto ui = controller.uiSetting(); ui != savedUi) {
            savedUi = ui;
            if (const auto error = uiFile.save(ui)) log->error("[APP-UI-SAVE] {}", error->detail);
        }
        if (const auto labels = controller.labelSettings(); labels != savedLabels) {
            savedLabels = labels;
            if (const auto error = labelFile.save(labels)) log->error("[APP-LABEL-SAVE] {}", error->detail);
        }
        if (const auto map = controller.mapSettings(); map != savedMap) {
            savedMap = map;
            if (const auto error = mapFile.save(map)) log->error("[APP-MAP-SAVE] {}", error->detail);
        }
        if (const auto theme = controller.themeSetting(); theme != savedTheme) {
            savedTheme = theme;
            if (const auto error = themeFile.save(theme)) log->error("[APP-THEME-SAVE] {}", error->detail);
        }
        if (const auto setting = phones.setting(); setting != savedPhones) {
            savedPhones = setting;
            if (const auto error = phoneFile.save(setting)) log->error("[APP-PHONE-SAVE] {}", error->detail);
        }
        if (controller.quitting()) break;
        std::this_thread::sleep_for(kLoopEvery);
    }
    msfsLink.close();
    for (const auto& message : chasePlaneSwitch.finish()) chasePlane.send(message);
    chasePlane.poll(false, app::Clock::now());
    log->info("[APP-STOP] Spyglass stopped");
    return 0;
}

// `run`, with what ends it early said and logged. Nothing may leave a thread by an exception.
int runSafely(const std::shared_ptr<spdlog::logger>& log, bool turnWindowOn,
              std::optional<std::uint32_t> startedBy, Shared& shared, window::Window& window) {
    try {
        return run(log, turnWindowOn, startedBy, shared, window);
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        log->critical("[APP-FATAL] {}", e.what());
        return 1;
    }
}

// The camera's loop on a thread of its own, so a slow page can't hold a frame up, and Spyglass's window
// (ADR 0021), whenever it is on, on this one, the main one, as macOS demands.
int runWithWindow(const std::shared_ptr<spdlog::logger>& log, bool turnWindowOn,
                  std::optional<std::uint32_t> startedBy) {
    window::Window* opened = nullptr;
    Shared shared{.gaps = {}, .ui = app::UiLink([&opened] { opened->poke(); }), .window = {}};
    std::optional<app::Clock::time_point> measuresAt;
    window::Window window(
        dataDir() / "WebView2",
        {.wanted = [&] { return shared.window.wanted(); },
         .closed = app::requestStop,
         .received = [&](std::string message) { shared.ui.received(std::move(message)); },
         .take = [&](bool shown) { return shared.ui.take(shown); },
         .everySecond =
             [&](const window::Health& health) {
                 const auto now = app::Clock::now();
                 if (measuresAt && now < *measuresAt) return;
                 measuresAt = now + kMeasuresEvery;
                 log->info("[APP-WINDOW] {}, page's memory {} MB, longest wait {:.1f} ms",
                           health.shown ? "shown" : "minimised",
                           health.pageBytes ? std::to_string(*health.pageBytes / (1024 * 1024)) : "unknown",
                           milliseconds(shared.gaps.take()));
             }});
    opened = &window;
    int code = 1;
    std::thread loop([&] {
        code = runSafely(log, turnWindowOn, startedBy, shared, window);
        shared.window.finish();
        window.poke();
    });
    while (shared.window.wait()) {
        const auto failure =
            window.run(shared.window.atStart() ? window::Opening::AsStarted : window::Opening::InSight);
        shared.ui.take(false);
        if (failure) {
            log->error("[APP-WINDOW] {}", failure->detail);
            shared.window.failed(failure->detail);
        }
    }
    loop.join();
    return code;
}

/// Ends the process without the C library's own clean-up, which can wait for ever for the thread that is
/// still reading the keyboard. `run` has already closed everything else.
[[noreturn]] void endProcess(int code) {
    spdlog::shutdown();  // writes out the log
    std::cout.flush();
    std::cerr.flush();
    std::_Exit(code);
}

}  // namespace

int main(int argc, char** argv) {
    // --help and --version answer before the log or the socket is opened.
    const std::vector<std::string_view> args(argv + 1, argv + argc);
    const auto invocation = app::parseArguments(args);
    if (std::holds_alternative<app::ShowHelp>(invocation)) {
        std::cout << app::helpText() << std::endl;
        return 0;
    }
    if (std::holds_alternative<app::ShowVersion>(invocation)) {
        std::cout << app::versionText() << std::endl;
        return 0;
    }
    if (const auto* bad = std::get_if<app::BadArguments>(&invocation)) {
        std::cerr << bad->message << std::endl;
        return 2;
    }
    int code = 1;
    try {
        const auto log = openLog();
        log->info("[APP-START] Spyglass started");
        std::optional<std::uint32_t> startedBy;
        if (const auto* started = std::get_if<app::RunForEuroScope>(&invocation))
            startedBy = started->process;
        code = runWithWindow(log, std::holds_alternative<app::RunWindow>(invocation), startedBy);
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
    }
    endProcess(code);
}
