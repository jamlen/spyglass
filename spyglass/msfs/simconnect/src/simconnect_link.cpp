#include "spyglass/msfs/simconnect_link.h"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

#include "spyglass/msfs/client/client.h"
#include "spyglass/msfs/label_panel.h"

namespace spyglass::msfs {

namespace {

namespace own = session::ownership;

constexpr const char* kClientName = "Spyglass";
constexpr const wchar_t* kClientDll = L"spyglass-msfs.dll";
/// How long MSFS has to answer a new connection.
constexpr Clock::duration kGreetingWait = std::chrono::seconds(5);

enum Define : std::uint32_t { kPositionDefine = 1, kListingDefine = 2, kTimeDefine = 3 };
enum Request : std::uint32_t {
    kFrameRequest = 1,
    kTargetRequest = 2,
    kListingRequest = 3,
    kNeighbourListing = 4,
    kTimeRequest = 5,
    // One for each aircraft near the camera, from here up.
    kNeighbourRequest = 1000
};
enum Input : std::uint32_t { kKeysInput = 1 };
enum Notify : std::uint32_t { kKeysNotify = 1 };

// Spyglass's own look and zoom keys in MSFS, until it is known whether MSFS's camera keys can be
// caught (ADR 0012 rule 6). Each key's down event is kKeyDownEvent plus its index here; its up event,
// kKeyUpEvent plus the index.
struct KeyBinding {
    const char* input;
    const char* name;
    sim::Key key;
};
constexpr KeyBinding kKeyBindings[] = {
    {"VK_LCONTROL+VK_LEFT", "Ctrl+Left", sim::Key::LookLeft},
    {"VK_LCONTROL+VK_RIGHT", "Ctrl+Right", sim::Key::LookRight},
    {"VK_LCONTROL+VK_UP", "Ctrl+Up", sim::Key::LookUp},
    {"VK_LCONTROL+VK_DOWN", "Ctrl+Down", sim::Key::LookDown},
    {"VK_LCONTROL+VK_PRIOR", "Ctrl+Page Up", sim::Key::ZoomIn},
    {"VK_LCONTROL+VK_NEXT", "Ctrl+Page Down", sim::Key::ZoomOut},
};
constexpr std::uint32_t kKeyDownEvent = 100;
constexpr std::uint32_t kKeyUpEvent = 200;
constexpr std::uint32_t kPanelEvent = 300;
constexpr std::uint32_t kKeyCount = std::size(kKeyBindings);

// The mask the spike's camera runs all used, which MSFS was seen to obey (ADR 0001).
constexpr std::uint32_t kPoseMask = client::kMaskRotation | client::kMaskReferential;

#pragma pack(push, 1)
// kPositionDefine: the user aircraft (one message per visual frame, the frame clock) and the target.
struct PositionData {
    double latDeg, lonDeg, altM, headingDeg;
};

// kListingDefine: one aircraft from a by-type listing.
struct ListingData {
    double latDeg, lonDeg, altM;
    char atcId[32];
    double wingspanM;
    char atcModel[32];
    double headingDeg;
    // 1 or 0, and its height.
    double onGround, aboveGroundM;
};

// kTimeDefine: the time in the sim, UTC.
struct TimeData {
    double secondsOfDay, day, month, year;
};
#pragma pack(pop)

std::optional<own::CameraAvailability> availability(client::CameraState state) {
    switch (state) {
        case client::CameraState::NotAcquired:
            return own::CameraAvailability::NotAcquired;
        case client::CameraState::Acquired:
            return own::CameraAvailability::Acquired;
        case client::CameraState::AcquiredByOther:
            return own::CameraAvailability::AcquiredByOther;
        case client::CameraState::UserDisabled:
            return own::CameraAvailability::UserDisabled;
        default:
            return std::nullopt;
    }
}

client::Camera cameraFor(const Pose& pose) {
    client::Camera c{};
    // WORLD position: X latitude, Y longitude (degrees), Z altitude (m MSL) (ADR 0001 rule 3).
    c.x = c.targetX = pose.camera.latDeg;
    c.y = c.targetY = pose.camera.lonDeg;
    c.z = c.targetZ = pose.camera.altM;
    c.positionReferential = client::Referential::World;
    // Pitch is positive down (ADR 0001 rule 3).
    c.pitch = static_cast<float>(-pose.aim.pitchDeg);
    c.bank = 0;
    c.heading = static_cast<float>(pose.aim.headingDeg);
    c.rotationReferential = client::Referential::World;
    c.fov = fovFor(pose.zoom);
    return c;
}

}  // namespace

struct SimConnectLink::Impl {
    spdlog::logger& log;
    client::Client* handle = nullptr;
    /// When the connection was opened, until MSFS answers it.
    std::optional<Clock::time_point> greetedAt;
    std::optional<Clock::time_point> triedAt;
    std::optional<bool> dllLoaded;
    std::optional<Clock::time_point> reportedAt;
    bool reportNow = false;
    Traffic traffic;
    Core core{traffic};
    std::optional<std::uint32_t> following;
    // The aircraft near the camera followed every frame, and the request each has.
    std::map<std::uint32_t, std::uint32_t> neighbours;
    std::unordered_map<std::uint32_t, std::string> calls;
    Clock::time_point now{};
    bool shortDataLogged = false;
    bool callErrorLogged = false;
    bool keyLogged = false;
    LabelPanel panel;
    std::set<std::string> toolbarLogged;
    std::string panelText;
    bool panelLogged = false;
    bool panelErrorLogged = false;

    explicit Impl(spdlog::logger& l) : log(l) {}

    // Whether MSFS has answered, so calls can be made.
    bool ready() const { return handle && !greetedAt; }

    // Whether the label panel is open; logs a change.
    bool panelOpen(Clock::time_point at) {
        const bool open = ready() && panel.open(at);
        if (open != panelLogged) log.info("[MSFS-PANEL] the label panel is {}", open ? "open" : "closed");
        panelLogged = open;
        return open;
    }

    void tellPanel(const std::optional<std::string>& message) {
        if (!message) return;
        call("CallCommBusEvent",
             client::msfsCallCommBus(handle, kLabelEvent, client::Broadcast::ToJs, message->c_str(),
                                     static_cast<std::uint32_t>(message->size() + 1)));
    }

    // Whether `d` holds `size` bytes of data. MSFS leaves out a variable it doesn't know, moving the
    // rest up, so a short message means the definition is wrong: logged once a connection.
    bool holds(const client::ObjectDataMessage* d, std::size_t size) {
        if (d->size >= sizeof *d + size) return true;
        if (!shortDataLogged)
            log.error(
                "[MSFS-DATA-SHORT] request {} sent {} bytes, fewer than expected: a variable is unknown "
                "to MSFS; its data is ignored",
                std::uint32_t{d->request}, std::uint32_t{d->size});
        shortDataLogged = true;
        return false;
    }

    // `m` as the message its id says it is, or null if it is too short to be one.
    template <class T>
    static const T* as(const client::Message* m) {
        return m->size >= sizeof(T) ? static_cast<const T*>(m) : nullptr;
    }

    // Records which call each send id was, so an exception can name it.
    bool call(const char* what, bool sent) {
        if (calls.size() > 10000) calls.clear();
        calls[client::msfsLastSentId(handle)] = what;
        if (sent) return true;
        // Once a connection: after the first, every call fails until `poll` sees that MSFS has gone.
        if (!callErrorLogged) log.error("[MSFS-CALL] {} failed: MSFS has gone", what);
        callErrorLogged = true;
        return false;
    }

    // spyglass-msfs.dll is delay-loaded, so a missing DLL would fault at the first call. Loading it here
    // first turns that into a logged error, once.
    bool loadDll() {
        if (!dllLoaded) {
            dllLoaded = LoadLibraryW(kClientDll) != nullptr;
            if (!*dllLoaded)
                log.error(
                    "[MSFS-DLL] can't load spyglass-msfs.dll (error {}): MSFS can't be used; it belongs "
                    "beside spyglass.exe",
                    GetLastError());
        }
        return *dllLoaded;
    }

    void open() {
        if (!loadDll()) return;
        handle = client::msfsOpen(kClientName);
        if (!handle) return;
        greetedAt = now;
        callErrorLogged = false;
        calls.clear();
        calls[client::msfsLastSentId(handle)] = "Open";
    }

    void define(Define definition, const char* variable, const char* units,
                client::DataType type = client::DataType::Float64) {
        call("AddToDataDefinition",
             client::msfsAddToDataDefinition(handle, definition, variable, units, type));
    }

    void request(const char* what, std::uint32_t request, Define definition, std::uint32_t object,
                 client::Period period) {
        call(what, client::msfsRequestData(handle, request, definition, object, period));
    }

    // MSFS has answered: asks it for everything Spyglass follows.
    void opened(const client::OpenMessage* m) {
        if (!greetedAt) return;
        greetedAt.reset();
        log.info("[MSFS-OPEN] connected to MSFS: {} {}.{}.{}.{}",
                 std::string(m->application, strnlen(m->application, sizeof m->application)),
                 std::uint32_t{m->major}, std::uint32_t{m->minor}, std::uint32_t{m->buildMajor},
                 std::uint32_t{m->buildMinor});
        shortDataLogged = false;
        define(kPositionDefine, "PLANE LATITUDE", "degrees");
        define(kPositionDefine, "PLANE LONGITUDE", "degrees");
        define(kPositionDefine, "PLANE ALTITUDE", "meters");
        define(kPositionDefine, "PLANE HEADING DEGREES TRUE", "degrees");
        define(kListingDefine, "PLANE LATITUDE", "degrees");
        define(kListingDefine, "PLANE LONGITUDE", "degrees");
        define(kListingDefine, "PLANE ALTITUDE", "meters");
        define(kListingDefine, "ATC ID", nullptr, client::DataType::String32);
        define(kListingDefine, "WING SPAN", "meters");
        define(kListingDefine, "ATC MODEL", nullptr, client::DataType::String32);
        define(kListingDefine, "PLANE HEADING DEGREES TRUE", "degrees");
        define(kListingDefine, "SIM ON GROUND", "bool");
        define(kListingDefine, "PLANE ALT ABOVE GROUND", "meters");
        request("RequestData frame", kFrameRequest, kPositionDefine, client::kUserObject,
                client::Period::VisualFrame);
        define(kTimeDefine, "ZULU TIME", "seconds");
        for (const char* name : {"ZULU DAY OF MONTH", "ZULU MONTH OF YEAR", "ZULU YEAR"})
            define(kTimeDefine, name, "number");
        request("RequestData time", kTimeRequest, kTimeDefine, client::kUserObject, client::Period::Second);
        mapKeys();
        // Without it, MSFS only sends a status in reply to CameraAcquire (spike finding 12).
        call("SubscribeToCameraStatus", client::msfsSubscribeToCameraStatus(handle));
        call("CameraGet", client::msfsCameraGet(handle, client::Referential::World));
        call("SubscribeToCommBus", client::msfsSubscribeToCommBus(handle, kPanelEvent, kLabelPanelEvent));
        following.reset();
        neighbours.clear();
        reportNow = true;
        make(core.connected());
    }

    void mapKeys() {
        keyLogged = false;
        for (std::uint32_t i = 0; i < kKeyCount; ++i) {
            // A key can only be mapped to a client event MSFS knows: an unnamed one is Spyglass's own.
            // Without it, MSFS 2024 refuses the mapping with exception 1.
            for (const std::uint32_t event : {kKeyDownEvent + i, kKeyUpEvent + i}) {
                call("MapEvent", client::msfsMapEvent(handle, event));
                call("AddEventToGroup", client::msfsAddEventToGroup(handle, kKeysNotify, event));
            }
            const std::string what = std::string("MapInput ") + kKeyBindings[i].name;
            call(what.c_str(), client::msfsMapInput(handle, kKeysInput, kKeyBindings[i].input,
                                                    kKeyDownEvent + i, kKeyUpEvent + i));
        }
        call("SetGroupPriority", client::msfsSetGroupPriority(handle, kKeysNotify, client::kHighestPriority));
        call("SetInputGroupPriority",
             client::msfsSetInputGroupPriority(handle, kKeysInput, client::kHighestPriority));
        call("SetInputGroupOn", client::msfsSetInputGroupOn(handle, kKeysInput, true));
    }

    void key(std::uint32_t event) {
        const bool down = event >= kKeyDownEvent && event < kKeyDownEvent + kKeyCount;
        const bool up = event >= kKeyUpEvent && event < kKeyUpEvent + kKeyCount;
        if (!down && !up) {
            log.error("[MSFS-EVENT] unknown event {}", event);
            return;
        }
        const KeyBinding& binding = kKeyBindings[event - (down ? kKeyDownEvent : kKeyUpEvent)];
        if (!keyLogged) {
            // The keys are a guess until tried (ADR 0012): this shows the first one MSFS passed on.
            log.info("[MSFS-KEY] MSFS passes on Spyglass's keys: {} {}", binding.name, down ? "down" : "up");
            keyLogged = true;
        }
        if (up) {
            core.keyUp(binding.key);
            return;
        }
        core.keyDown(binding.key, now);
        reportNow = true;
    }

    // The label panel's message, which MSFS may send in parts.
    void panelSaid(const client::CommBusMessage* m) {
        if (m->size <= sizeof *m || m->event != kPanelEvent) return;
        const auto* text = reinterpret_cast<const char*>(m + 1);
        if (m->entry == 0) panelText.clear();
        panelText.append(text, strnlen(text, m->size - sizeof *m));
        if (m->entry + 1 < m->outOf) return;
        if (!panel.received(panelText, now)) {
            if (!panelErrorLogged)
                log.error("[MSFS-PANEL-MSG] can't read the label panel's message: {:.200}", panelText);
            panelErrorLogged = true;
        }
        if (const auto said = panel.toolbarSaid(); said && toolbarLogged.insert(*said).second) {
            log.info("[MSFS-TOOLBAR] {:.200}", *said);
        }
    }

    void disconnect(const char* why) {
        panel.reset();
        log.info("[MSFS-CLOSE] {}", why);
        client::msfsClose(handle);
        handle = nullptr;
        greetedAt.reset();
        reportedAt.reset();
    }

    void make(std::optional<CameraCall> c) {
        if (!c || !ready()) return;
        if (*c == CameraCall::Acquire) {
            log.info("[MSFS-ACQUIRE] asking MSFS for the camera");
            call("CameraAcquire", client::msfsCameraAcquire(handle, kClientName));
        } else {
            log.info("[MSFS-RELEASE] giving MSFS its camera back");
            call("CameraRelease", client::msfsCameraRelease(handle, ""));
        }
    }

    void handle_(const client::Message* m) {
        switch (static_cast<client::MessageId>(m->id)) {
            case client::MessageId::Open:
                if (const auto* o = as<client::OpenMessage>(m)) opened(o);
                return;
            case client::MessageId::Quit:
                disconnect("MSFS is closing");
                return;
            case client::MessageId::Exception: {
                const auto* e = as<client::ExceptionMessage>(m);
                if (!e) return;
                if (e->exception == client::kCameraException) {
                    core.rejected(now);
                    return;
                }
                const auto i = calls.find(e->sendId);
                log.error("[MSFS-EXC] exception {} from {} (parameter {})", std::uint32_t{e->exception},
                          i == calls.end() ? std::string("an unknown call") : i->second,
                          std::uint32_t{e->parameter});
                return;
            }
            case client::MessageId::Event:
                if (const auto* e = as<client::EventMessage>(m)) key(e->event);
                return;
            case client::MessageId::CommBus:
                if (const auto* c = as<client::CommBusMessage>(m)) panelSaid(c);
                return;
            case client::MessageId::CameraStatus: {
                const auto* s = as<client::CameraStatusMessage>(m);
                if (!s) return;
                const auto a = availability(s->state);
                if (!a) {
                    log.error("[MSFS-STATUS] unknown camera state {}", static_cast<std::uint32_t>(s->state));
                    return;
                }
                log.info("[MSFS-STATUS] camera state {}", static_cast<std::uint32_t>(s->state));
                make(core.status(*a));
                reportNow = true;
                return;
            }
            case client::MessageId::CameraData: {
                const auto* d = as<client::CameraDataMessage>(m);
                if (!d) return;
                const client::Camera& c = d->camera;
                core.simView(readbackView({c.x, c.y, c.z}, c.pitch, c.bank, c.fov));
                return;
            }
            case client::MessageId::ObjectData: {
                const auto* d = as<client::ObjectDataMessage>(m);
                if (!d) return;
                PositionData p;
                if (d->request == kTargetRequest && holds(d, sizeof p)) {
                    std::memcpy(&p, d + 1, sizeof p);
                    traffic.moved(d->object, {p.latDeg, p.lonDeg, p.altM}, p.headingDeg);
                }
                if (d->request >= kNeighbourRequest && holds(d, sizeof p)) {
                    std::memcpy(&p, d + 1, sizeof p);
                    core.neighbours().moved(d->object, {p.latDeg, p.lonDeg, p.altM}, p.headingDeg);
                }
                if (TimeData t; d->request == kTimeRequest && holds(d, sizeof t)) {
                    std::memcpy(&t, d + 1, sizeof t);
                    core.time(simTime(t.secondsOfDay, t.day, t.month, t.year));
                }
                if (d->request == kFrameRequest) {
                    if (holds(d, sizeof p)) {
                        std::memcpy(&p, d + 1, sizeof p);
                        core.neighbours().user({p.latDeg, p.lonDeg, p.altM});
                    }
                    frame();
                }
                return;
            }
            case client::MessageId::ObjectDataByType: {
                const auto* d = as<client::ObjectDataMessage>(m);
                // A listing that finds nothing still sends one reply, with no data (spike finding 13).
                if (!d || d->outOf == 0) return;
                ListingData l;
                if (!holds(d, sizeof l)) return;
                std::memcpy(&l, d + 1, sizeof l);
                l.atcId[sizeof l.atcId - 1] = '\0';
                l.atcModel[sizeof l.atcModel - 1] = '\0';
                if (d->request == kNeighbourListing) {
                    core.neighbours().listed(d->object, l.atcId, {l.latDeg, l.lonDeg, l.altM},
                                             airframeFor(l.wingspanM, l.atcModel), l.headingDeg,
                                             l.onGround != 0 ? 0 : l.aboveGroundM);
                    return;
                }
                // The raw values, to see what a model gives when the size comes out wrong (issue #33).
                if (traffic.listed(d->object, l.atcId, {l.latDeg, l.lonDeg, l.altM}, l.wingspanM, l.atcModel,
                                   l.headingDeg))
                    log.info("[MSFS-FOUND] {} is object {}: ATC MODEL '{}', WING SPAN {} m", l.atcId,
                             d->object, l.atcModel, l.wingspanM);
                return;
            }
            default:
                return;
        }
    }

    void frame() {
        const auto pose = core.frame(now);
        if (!pose) return;
        const client::Camera c = cameraFor(*pose);
        call("CameraSet", client::msfsCameraSet(handle, &c, kPoseMask));
    }

    // Lists the aircraft near the camera, and follows them every frame, while they are wanted.
    void followNeighbours() {
        sim::Neighbours& n = core.neighbours();
        const auto wanted = n.followed();
        std::erase_if(neighbours, [&](const auto& followed) {
            if (std::ranges::find(wanted, followed.first) != wanted.end()) return false;
            request("RequestData neighbour stop", followed.second, kPositionDefine, followed.first,
                    client::Period::Never);
            return true;
        });
        for (const std::uint32_t object : wanted) {
            if (neighbours.contains(object)) continue;
            std::uint32_t id = kNeighbourRequest;
            const auto taken = [&](const auto& followed) { return followed.second == id; };
            while (std::ranges::any_of(neighbours, taken)) ++id;
            neighbours[object] = id;
            request("RequestData neighbour", id, kPositionDefine, object, client::Period::VisualFrame);
        }
        // MSFS lists around the user's aircraft, not the camera.
        if (n.scanDue())
            call("RequestDataByType neighbours",
                 client::msfsRequestDataByType(handle, kNeighbourListing, kListingDefine, n.scanRadiusM(),
                                               client::ObjectType::Aircraft));
    }

    // Follows the found target every frame, and lists the traffic while it isn't found.
    void follow() {
        if (traffic.followed() != following) {
            if (following)
                request("RequestData stop", kTargetRequest, kPositionDefine, *following,
                        client::Period::Never);
            following = traffic.followed();
            if (following)
                request("RequestData target", kTargetRequest, kPositionDefine, *following,
                        client::Period::VisualFrame);
        }
        if (traffic.scanDue())
            call("RequestDataByType",
                 client::msfsRequestDataByType(handle, kListingRequest, kListingDefine, kScanRadiusM,
                                               client::ObjectType::Aircraft));
    }
};

SimConnectLink::SimConnectLink(spdlog::logger& log) : impl_(std::make_unique<Impl>(log)) {}

SimConnectLink::~SimConnectLink() { close(); }

void SimConnectLink::poll(Clock::time_point now) {
    Impl& i = *impl_;
    i.now = now;
    if (!i.handle) {
        if (i.triedAt && now - *i.triedAt < kConnectRetry) return;
        i.triedAt = now;
        i.open();
        if (!i.handle) return;
    }
    if (i.ready()) i.core.tick(now);
    const client::Message* m = nullptr;
    client::Next next = client::Next::None;
    while (i.handle && (next = client::msfsNext(i.handle, &m)) == client::Next::Got) i.handle_(m);
    if (!i.handle) return;
    if (next == client::Next::Gone) {
        // MSFS can crash without a Quit.
        i.log.error("[MSFS-GONE] MSFS stopped answering: reconnecting");
        i.disconnect("MSFS stopped answering");
        return;
    }
    if (i.greetedAt) {
        if (now - *i.greetedAt < kGreetingWait) return;
        i.log.error("[MSFS-GREETING] MSFS didn't answer the new connection: trying again");
        i.disconnect("MSFS didn't answer");
        return;
    }
    i.follow();
    i.followNeighbours();
}

void SimConnectLink::send(const protocol::Intent& intent) {
    impl_->make(impl_->core.received(intent));
    impl_->reportNow = true;
}

std::optional<sim::Report> SimConnectLink::report(Clock::time_point now) {
    Impl& i = *impl_;
    if (!i.ready()) return std::nullopt;
    if (!i.reportNow && i.reportedAt && now - *i.reportedAt < kReportEvery) return std::nullopt;
    i.reportNow = false;
    i.reportedAt = now;
    if (!i.call("CameraGet", client::msfsCameraGet(i.handle, client::Referential::World)))
        return std::nullopt;
    return i.core.report();
}

void SimConnectLink::wantNeighbours(bool seen, std::optional<double> aroundM) {
    impl_->core.neighbours().want(seen, aroundM);
}

void SimConnectLink::wantPanel(bool wanted, Clock::time_point now) {
    Impl& i = *impl_;
    if (!i.panel.askToOpen(i.ready() && wanted, now)) return;
    const char nothing[] = "{}";
    i.call(
        "CallCommBusEvent open",
        client::msfsCallCommBus(i.handle, kLabelOpenEvent, client::Broadcast::ToJs, nothing, sizeof nothing));
}

bool SimConnectLink::panelOpening(Clock::time_point now) const { return impl_->panel.opening(now); }

bool SimConnectLink::showLabels(const std::optional<label::Label>& label, const std::vector<label::Tag>& tags,
                                bool night, Clock::time_point now) {
    Impl& i = *impl_;
    if (!i.panelOpen(now)) return false;
    i.tellPanel(i.panel.next(label, tags, night, now));
    return true;
}

bool SimConnectLink::showLabels(const std::vector<label::RadarTag>& radar, bool night,
                                Clock::time_point now) {
    Impl& i = *impl_;
    if (!i.panelOpen(now)) return false;
    i.tellPanel(i.panel.next(radar, night, now));
    return true;
}

void SimConnectLink::close() {
    Impl& i = *impl_;
    if (!i.handle) return;
    showLabels(std::nullopt, {}, false, i.now + kLabelResend);
    i.make(i.core.disable());
    i.disconnect("Spyglass is closing");
}

}  // namespace spyglass::msfs
