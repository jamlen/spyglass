#include "spyglass/overlay/overlay.h"

#include <algorithm>
#include <cstdlib>
#include <cwctype>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "draw.h"
#include "spyglass/label/glide.h"

namespace spyglass::overlay {

namespace {

using label::Pixels;

constexpr const wchar_t* kClass = L"SpyglassLabel";

// The sims' programs, in lower case.
bool isProgramOf(sim::Sim sim, std::wstring_view exe) {
    if (sim == sim::Sim::XPlane) return exe == L"x-plane.exe";
    return exe == L"flightsimulator2024.exe" || exe == L"flightsimulator.exe";
}

std::wstring programOf(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return {};
    wchar_t path[1024];
    DWORD n = static_cast<DWORD>(std::size(path));
    const bool ok = QueryFullProcessImageNameW(process, 0, path, &n) != 0;
    CloseHandle(process);
    if (!ok) return {};
    std::wstring name(path, n);
    name.erase(0, name.find_last_of(L'\\') + 1);
    for (wchar_t& c : name) c = static_cast<wchar_t>(std::towlower(c));
    return name;
}

// The sim's largest window: X-Plane's popped-out panels are windows of its too.
struct Search {
    sim::Sim sim;
    HWND best = nullptr;
    LONG area = 0;
};

BOOL CALLBACK consider(HWND window, LPARAM param) {
    auto& search = *reinterpret_cast<Search*>(param);
    RECT r;
    if (!IsWindowVisible(window) || !GetClientRect(window, &r)) return TRUE;
    const LONG area = r.right * r.bottom;
    if (area <= search.area || !isProgramOf(search.sim, programOf(window))) return TRUE;
    search.best = window;
    search.area = area;
    return TRUE;
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    // Clicks go through to the sim.
    if (message == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcW(window, message, w, l);
}

// Works in the screen's real pixels while alive, whatever its scaling.
class RealPixels {
  public:
    RealPixels() : before_(SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {}
    ~RealPixels() {
        if (before_) SetThreadDpiAwarenessContext(before_);
    }
    RealPixels(const RealPixels&) = delete;
    RealPixels& operator=(const RealPixels&) = delete;

  private:
    DPI_AWARENESS_CONTEXT before_;
};

// The most labels drawn anew in one update, so that many at once don't hold up the sim's camera: the rest
// follow in the next.
constexpr int kMostDrawn = 8;

// What a label's window shows, whatever its place on the screen.
struct Look {
    // Without its spot, which changes all the time.
    std::variant<label::Card, label::Tag, label::RadarTag> what;
    bool night = false;
    Pixels size;
    // A card's or a tag's pointer.
    int pointerX = 0;
    bool below = true;
    // The ends of a controller's line, from the box's corner.
    Pixels from, to;
};

// Whether `drawn` will do for `wanted`. A line a pixel out isn't seen, and its ends are rounded apart from
// the box's corner, so it would be drawn anew all the time.
bool willDo(const Look& drawn, const Look& wanted) {
    const auto aligned = [](Pixels a, Pixels b) {
        return std::abs(a.x - b.x) <= 1 && std::abs(a.y - b.y) <= 1;
    };
    return drawn.what == wanted.what && drawn.night == wanted.night && drawn.size == wanted.size &&
           std::abs(drawn.pointerX - wanted.pointerX) <= 1 && drawn.below == wanted.below &&
           aligned(drawn.from, wanted.from) && aligned(drawn.to, wanted.to);
}

// Whether a label with the look `next` is on the same side of its aircraft as with `was`: it jumps to
// another.
bool sameSide(const Look& was, const Look& next) {
    return was.what.index() == next.what.index() && was.below == next.below &&
           (was.from.x > 0) == (next.from.x > 0) && (was.from.y > 0) == (next.from.y > 0);
}

// A label to show, and where the corner of its card, tag or box goes in the sim's picture.
struct Shown {
    std::string callsign;
    Look look;
    Pixels at;
};

// One label's window.
struct Window {
    HWND handle = nullptr;
    // The aircraft it is on, or was last.
    std::string callsign;
    bool shown = false;
    // What it last drew, how large that is, and its top left from the corner of the card, tag or box.
    std::optional<Look> look;
    Pixels size, corner;
    // Where the corner of the card, tag or box is in the sim's picture, and the window's on the screen.
    label::Glide glide;
    POINT at{};
};

}  // namespace

struct Overlay::Impl {
    spdlog::logger& log;
    ULONG_PTR gdiplus = 0;
    // As many as there have been labels at once.
    std::vector<Window> windows;
    HWND simWindow = nullptr;
    sim::Sim simOf = sim::Sim::Msfs;
    std::optional<Clock::time_point> foundAt, updatedAt, movedAt;
    // The labels as last given, and how long they take to get where they are to be.
    std::optional<label::Label> card;
    std::vector<label::Tag> tags;
    std::vector<label::RadarTag> boxes;
    label::Pace pace;
    Clock::duration glideFor{};
    // The top left of the sim's picture on the screen.
    POINT pictureAt{};
    bool missingLogged = false;
    bool failureLogged = false;
    label::TagPlacer tagPlacer;
    label::RadarPlacer radarPlacer;

    // The logo of `logoOf`, or none. Read again only for another airline.
    std::filesystem::path logos;
    std::string logoOf;
    std::unique_ptr<Gdiplus::Bitmap> logo;

    Impl(spdlog::logger& l, std::filesystem::path folder) : log(l), logos(std::move(folder)) {}

    // The logo for `code`, three letters or empty.
    Gdiplus::Bitmap* logoFor(const std::string& code) {
        if (code == logoOf) return logo.get();
        logoOf = code;
        logo.reset();
        if (code.empty()) return nullptr;
        logo = loadPicture((logos / (code + ".png")).wstring());
        log.info("[OVL-LOGO] {} logo for {}", logo ? "found a" : "no", code);
        return logo.get();
    }

    void fail(const char* what) {
        if (!failureLogged)
            log.error("[OVL-CALL] {} failed: {}; the label may not show", what, GetLastError());
        failureLogged = true;
    }

    // Made on first use, so a run that never shows a label has no window.
    bool start() {
        if (gdiplus) return true;
        if (failureLogged) return false;
        const Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&gdiplus, &input, nullptr) != Gdiplus::Ok) {
            gdiplus = 0;
            fail("GdiplusStartup");
            return false;
        }
        WNDCLASSW c{};
        c.lpfnWndProc = windowProc;
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpszClassName = kClass;
        RegisterClassW(&c);
        return true;
    }

    // The window for the label on `callsign`: the one it had, or else one whose aircraft isn't in `wanted`,
    // or a new one. Null if there can be no more.
    Window* windowFor(const std::string& callsign, const std::vector<Shown>& wanted) {
        const auto had = std::ranges::find(windows, callsign, &Window::callsign);
        if (had != windows.end()) return &*had;
        const auto free = std::ranges::find_if(windows, [&](const Window& w) {
            return std::ranges::find(wanted, w.callsign, &Shown::callsign) == wanted.end();
        });
        if (free != windows.end()) {
            hide(*free);
            free->callsign = callsign;
            free->look.reset();
            return &*free;
        }
        const HWND handle = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, kClass,
            L"Spyglass label", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!handle) {
            fail("CreateWindowEx");
            return nullptr;
        }
        windows.push_back(
            {.handle = handle, .callsign = callsign, .look = {}, .size = {}, .corner = {}, .glide = {}});
        return &windows.back();
    }

    static void hide(Window& w) {
        if (w.shown) ShowWindow(w.handle, SW_HIDE);
        w.shown = false;
    }

    void hideAll() {
        for (Window& w : windows) hide(w);
    }

    bool findSim(sim::Sim sim, Clock::time_point now) {
        if (simWindow && simOf == sim && IsWindow(simWindow) && IsWindowVisible(simWindow)) return true;
        if (simOf == sim && foundAt && now - *foundAt < kFindEvery) return false;
        if (simOf != sim) missingLogged = false;
        simOf = sim;
        foundAt = now;
        Search search{sim};
        EnumWindows(consider, reinterpret_cast<LPARAM>(&search));
        simWindow = search.best;
        if (simWindow) {
            log.info("[OVL-FOUND] the sim's window: {} square pixels", search.area);
            missingLogged = false;
        } else if (!missingLogged) {
            log.warn("[OVL-NO-WINDOW] can't find the sim's window: no labels are shown");
            missingLogged = true;
        }
        return simWindow != nullptr;
    }

    // Puts `bitmap`, of `w.size`, in the window, at `w.at`.
    bool upload(const Window& w, Gdiplus::Bitmap& bitmap) {
        HBITMAP dib = nullptr;
        if (bitmap.GetHBITMAP(Gdiplus::Color(0, 0, 0, 0), &dib) != Gdiplus::Ok) return false;
        const HDC screen = GetDC(nullptr);
        const HDC memory = CreateCompatibleDC(screen);
        const HGDIOBJ before = SelectObject(memory, dib);
        POINT at = w.at;
        SIZE extent{w.size.x, w.size.y};
        POINT origin{0, 0};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        const bool ok =
            UpdateLayeredWindow(w.handle, screen, &at, &extent, memory, &origin, 0, &blend, ULW_ALPHA) != 0;
        if (!ok) fail("UpdateLayeredWindow");
        SelectObject(memory, before);
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
        DeleteObject(dib);
        return ok;
    }

    // Keeps the labels just over the sim's window, so a window over the sim is over them too. Over a sim in
    // front they are topmost, as a full-screen sim may be.
    void restack() {
        constexpr UINT kKeep = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
        const auto topmost = [](HWND w) { return (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; };
        const bool onTop = GetForegroundWindow() == simWindow || topmost(simWindow);
        for (const Window& w : windows)
            if (w.shown && topmost(w.handle) != onTop)
                SetWindowPos(w.handle, onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, kKeep);
        if (onTop) return;
        // Those already over the sim with nothing else between, and the window over them.
        std::vector<HWND> inPlace;
        HWND over = GetWindow(simWindow, GW_HWNDPREV);
        for (; over && std::ranges::find(windows, over, &Window::handle) != windows.end();
             over = GetWindow(over, GW_HWNDPREV))
            inPlace.push_back(over);
        for (const Window& w : windows)
            if (w.shown && std::ranges::find(inPlace, w.handle) == inPlace.end())
                // After a topmost window the label would become topmost itself.
                SetWindowPos(w.handle, over && !topmost(over) ? over : HWND_TOP, 0, 0, 0, 0, kKeep);
    }

    // Where the sim's picture is on the screen, and how large; nothing when there is none to draw over.
    struct View {
        POINT corner{0, 0};
        Pixels picture;
        double viewWidth = 0;
    };
    std::optional<View> findView(sim::Sim sim, Clock::time_point now) {
        RECT r;
        View v;
        if (!start() || !findSim(sim, now) || IsIconic(simWindow) || !GetClientRect(simWindow, &r) ||
            !ClientToScreen(simWindow, &v.corner))
            return std::nullopt;
        v.picture = {static_cast<int>(r.right), static_cast<int>(r.bottom)};
        v.viewWidth = sim == sim::Sim::Msfs ? label::kMsfsViewWidthPerHeight * v.picture.y : v.picture.x;
        return v;
    }

    Picture drawn(const Shown& s) {
        const Look& look = s.look;
        const label::Placement place{.at = s.at, .below = look.below, .pointerX = look.pointerX};
        const auto along = [&](Pixels p) { return Pixels{s.at.x + p.x, s.at.y + p.y}; };
        if (const auto* card = std::get_if<label::Card>(&look.what))
            return draw(*card, place, look.size, logoFor(card->airlineCode), look.night);
        if (const auto* tag = std::get_if<label::Tag>(&look.what))
            return draw(*tag, place, look.size, look.night);
        return draw(std::get<label::RadarTag>(look.what),
                    label::RadarPlacement{.at = s.at, .from = along(look.from), .to = along(look.to)},
                    look.size, look.night);
    }

    // Where `w`'s top left is to be on the screen.
    POINT placeOf(const Window& w, Clock::time_point now) const {
        const Pixels at = w.glide.at(now);
        return {pictureAt.x + at.x + w.corner.x, pictureAt.y + at.y + w.corner.y};
    }

    // Moves the labels on along their way, all in one go.
    void move(Clock::time_point now) {
        if (movedAt && now - *movedAt < kMoveEvery) return;
        movedAt = now;
        std::vector<Window*> moving;
        for (Window& w : windows) {
            const POINT to = placeOf(w, now);
            if (w.shown && (to.x != w.at.x || to.y != w.at.y)) moving.push_back(&w);
        }
        if (moving.empty()) return;
        HDWP moves = BeginDeferWindowPos(static_cast<int>(moving.size()));
        for (Window* w : moving) {
            const POINT to = placeOf(*w, now);
            // A failure drops them all: the next move tries again.
            if (moves)
                moves = DeferWindowPos(moves, w->handle, nullptr, to.x, to.y, 0, 0,
                                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        }
        if (!moves || !EndDeferWindowPos(moves)) return fail("DeferWindowPos");
        for (Window* w : moving) w->at = placeOf(*w, now);
    }

    // Shows `wanted` and no others.
    void put(const std::vector<Shown>& wanted, Clock::time_point now) {
        int drawnNow = 0;
        for (const Shown& s : wanted) {
            Window* w = windowFor(s.callsign, wanted);
            if (!w) break;
            const bool redraw = !w->look || !willDo(*w->look, s.look);
            // What it says may wait for the next update, but not where it is.
            const bool waits = redraw && drawnNow >= kMostDrawn;
            if (waits && (!w->look || w->look->what.index() != s.look.what.index())) {
                hide(*w);
                continue;
            }
            if (w->shown && w->look && sameSide(*w->look, s.look))
                w->glide.go(s.at, now, glideFor);
            else
                w->glide.jump(s.at);
            if (redraw && !waits) {
                ++drawnNow;
                const Picture picture = drawn(s);
                w->look.reset();
                w->size = picture.size;
                w->corner = {picture.at.x - s.at.x, picture.at.y - s.at.y};
                w->at = placeOf(*w, now);
                if (!upload(*w, *picture.bitmap)) {
                    hide(*w);
                    continue;
                }
                w->look = s.look;
            } else if (!w->shown) {
                w->at = placeOf(*w, now);
                SetWindowPos(w->handle, nullptr, w->at.x, w->at.y, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            }
            if (!w->shown) ShowWindow(w->handle, SW_SHOWNOACTIVATE);
            w->shown = true;
        }
        for (Window& w : windows)
            if (std::ranges::find(wanted, w.callsign, &Shown::callsign) == wanted.end()) hide(w);
        restack();
    }

    // Runs the windows' messages. Returns whether an update is due, for the labels now in `card`, `tags` and
    // `boxes`, `changed` or not; between updates, moves them on.
    bool due(bool changed, Clock::time_point now) {
        for (const Window& w : windows) {
            MSG message;
            while (PeekMessageW(&message, w.handle, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
        }
        if (!card && tags.empty() && boxes.empty()) {
            hideAll();
            return false;
        }
        if (changed) glideFor = pace.heard(now);
        if (!changed && updatedAt && now - *updatedAt < kUpdateEvery) {
            const RealPixels realPixels;
            move(now);
            return false;
        }
        updatedAt = now;
        return true;
    }
};

Overlay::Overlay(spdlog::logger& log, std::filesystem::path logos)
    : impl_(std::make_unique<Impl>(log, std::move(logos))) {}

Overlay::~Overlay() {
    for (const Window& w : impl_->windows) DestroyWindow(w.handle);
    impl_->logo.reset();  // before GDI+ stops
    if (impl_->gdiplus) Gdiplus::GdiplusShutdown(impl_->gdiplus);
}

void Overlay::show(const std::optional<label::Label>& label, const std::vector<label::Tag>& tags, bool night,
                   sim::Sim sim, Clock::time_point now) {
    const bool changed = impl_->card != label || impl_->tags != tags || !impl_->boxes.empty();
    if (changed) {
        impl_->card = label;
        impl_->tags = tags;
        impl_->boxes.clear();
    }
    if (!impl_->due(changed, now)) return;
    const RealPixels realPixels;
    const auto view = impl_->findView(sim, now);
    if (!view) return impl_->hideAll();

    std::vector<Shown> wanted;
    const auto want = [&](const std::string& callsign, auto what, Pixels size, const label::Placement& p) {
        wanted.push_back({.callsign = callsign,
                          .look = {.what = std::move(what),
                                   .night = night,
                                   .size = size,
                                   .pointerX = p.pointerX,
                                   .below = p.below,
                                   .from = {},
                                   .to = {}},
                          .at = p.at});
    };
    std::optional<label::Placement> card;
    Pixels cardSize;
    if (label) {
        cardSize = label::cardSize(label->card, view->picture.y);
        card = label::place(label->spot, view->picture, view->viewWidth, cardSize);
    }
    if (card) want(label->card.callsign, label->card, cardSize, *card);
    const auto places = impl_->tagPlacer.place(tags, view->picture, view->viewWidth, card, cardSize);
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (!places[i]) continue;
        label::Tag tag = tags[i];
        tag.spot = {};
        want(tags[i].callsign, std::move(tag), label::tagSize(view->picture.y), *places[i]);
    }
    impl_->pictureAt = view->corner;
    impl_->put(wanted, now);
    impl_->move(now);
}

void Overlay::show(const std::vector<label::RadarTag>& tags, bool night, sim::Sim sim,
                   Clock::time_point now) {
    const bool changed = impl_->boxes != tags || impl_->card || !impl_->tags.empty();
    if (changed) {
        impl_->boxes = tags;
        impl_->card.reset();
        impl_->tags.clear();
    }
    if (!impl_->due(changed, now)) return;
    const RealPixels realPixels;
    const auto view = impl_->findView(sim, now);
    if (!view) return impl_->hideAll();

    std::vector<Shown> wanted;
    const auto places = impl_->radarPlacer.place(tags, view->picture, view->viewWidth);
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (!places[i]) continue;
        const label::RadarPlacement& p = *places[i];
        label::RadarTag tag = tags[i];
        tag.spot = {};
        wanted.push_back({.callsign = tags[i].callsign,
                          .look = {.what = std::move(tag),
                                   .night = night,
                                   .size = label::radarSize(view->picture.y),
                                   .from = {p.from.x - p.at.x, p.from.y - p.at.y},
                                   .to = {p.to.x - p.at.x, p.to.y - p.at.y}},
                          .at = p.at});
    }
    impl_->pictureAt = view->corner;
    impl_->put(wanted, now);
    impl_->move(now);
}

}  // namespace spyglass::overlay
