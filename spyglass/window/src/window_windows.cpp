// The window on Windows: Edge's engine, WebView2, in a plain Win32 window.
// windows.h must come first, then ole2.h: WebView2.h needs COM, which WIN32_LEAN_AND_MEAN leaves out.
// clang-format off
#include <windows.h>
#include <ole2.h>
#include <WebView2.h>
// clang-format on
#include <dwmapi.h>
#include <psapi.h>

#include <atomic>
#include <utility>

#include "spyglass/page.h"
#include "spyglass/window/window.h"
#include "words.h"

namespace spyglass::window {

namespace {

constexpr const wchar_t* kClass = L"SpyglassWindow";
constexpr const wchar_t* kTitle = L"Spyglass";
// At 96 dots an inch.
constexpr int kWidth = 1200;
constexpr int kHeight = 860;
// Inside the frame, for what the camera is on and nothing else.
constexpr int kSmallWidth = 620;
constexpr int kSmallHeight = 140;
constexpr UINT kPokeMessage = WM_APP + 1;
constexpr UINT_PTR kTimer = 1;
constexpr UINT kSecondMs = 1000;
// IDI_ICON1 in app/src/icon.rc.
constexpr int kIcon = 1;
// IDC_ARROW, which isn't wide unless UNICODE is defined.
constexpr int kArrow = 32512;

// Holds a COM object.
template <class T>
class Com {
  public:
    Com() = default;
    Com(const Com& other) : object_(other.object_) {
        if (object_) object_->AddRef();
    }
    Com& operator=(Com other) {
        std::swap(object_, other.object_);
        return *this;
    }
    ~Com() {
        if (object_) object_->Release();
    }

    // Holds `object`, which another holder keeps too.
    static Com sharing(T* object) {
        Com held;
        held.object_ = object;
        if (object) object->AddRef();
        return held;
    }
    // The same object's newer interface, or nothing if the installed WebView2 is too old for it.
    template <class U>
    Com<U> as() const {
        Com<U> other;
        if (object_) object_->QueryInterface(__uuidof(U), reinterpret_cast<void**>(other.out()));
        return other;
    }
    // For a call that gives an object. This must hold nothing.
    T** out() { return &object_; }
    T* get() const { return object_; }
    T* operator->() const { return object_; }
    explicit operator bool() const { return object_ != nullptr; }

  private:
    T* object_ = nullptr;
};

// A WebView2 callback, `Interface`, that calls a function.
template <class Interface, class... Args>
class Callback final : public Interface {
  public:
    explicit Callback(std::function<void(Args...)> call) : call_(std::move(call)) {}

    HRESULT STDMETHODCALLTYPE Invoke(Args... args) override {
        call_(args...);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** object) override {
        if (!object) return E_POINTER;
        *object = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(Interface)) return E_NOINTERFACE;
        *object = static_cast<Interface*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG left = --count_;
        if (left == 0) delete this;
        return left;
    }

  private:
    ~Callback() = default;

    std::atomic<ULONG> count_{0};
    std::function<void(Args...)> call_;
};

template <class Interface, class... Args, class Call>
Com<Interface> callback(Call call) {
    return Com<Interface>::sharing(new Callback<Interface, Args...>(std::move(call)));
}

std::wstring wide(const std::string& text) {
    const int from = static_cast<int>(text.size());
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), from, nullptr, 0);
    std::wstring out(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), from, out.data(), size);
    return out;
}

std::string narrow(std::wstring_view text) {
    const int from = static_cast<int>(text.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), from, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), from, out.data(), size, nullptr, nullptr);
    return out;
}

std::string hex(HRESULT result) {
    constexpr const char* kDigits = "0123456789abcdef";
    std::string text = "0x";
    for (int shift = 28; shift >= 0; shift -= 4)
        text += kDigits[(static_cast<unsigned long>(result) >> shift) & 0xf];
    return text;
}

std::optional<std::uint64_t> memoryOf(DWORD process) {
    const HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process);
    if (!handle) return std::nullopt;
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    const bool ok = GetProcessMemoryInfo(handle, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                                         sizeof(counters)) != 0;
    CloseHandle(handle);
    // What only it holds: the working set would count the engine's shared code once for each process.
    return ok ? std::optional<std::uint64_t>(counters.PrivateUsage) : std::nullopt;
}

}  // namespace

struct Window::Impl {
    std::filesystem::path dataFolder;
    Events events;
    std::atomic<HWND> window{nullptr};
    // A `kPokeMessage` is on its way, so another isn't needed.
    std::atomic<bool> poked{false};
    std::optional<Failure> failure;
    // How many times the window has opened.
    int turn = 0;
    // The size the window had before it was made small.
    std::optional<SIZE> large;
    Com<ICoreWebView2Environment> environment;
    Com<ICoreWebView2Controller> controller;
    Com<ICoreWebView2> page;

    std::optional<Failure> run(Opening opening);
    static LRESULT CALLBACK received(HWND window, UINT message, WPARAM w, LPARAM l);
    LRESULT handle(HWND from, UINT message, WPARAM w, LPARAM l);

    // Ends `run`, which returns the failure.
    void fail(const std::string& what, HRESULT result) {
        if (!failure) failure = Failure{what + " (" + hex(result) + ")"};
        PostQuitMessage(0);
    }

    void openPage();
    void gotController(ICoreWebView2Controller* given);
    void setUp();
    void show() { page->NavigateToString(wide(kPage).c_str()); }
    void fit();
    void resize(bool shrink);
    void colourFrame(bool dark);
    void setShown();
    void second();
    bool shown() const { return !IsIconic(window) && IsWindowVisible(window); }
    void pass();
    std::optional<std::uint64_t> pageBytes() const;
};

LRESULT CALLBACK Window::Impl::received(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_NCCREATE)
        SetWindowLongPtrW(window, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
    // Another thread never sends here, so the window's owner is alive.
    auto* impl = reinterpret_cast<Impl*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return impl ? impl->handle(window, message, w, l) : DefWindowProcW(window, message, w, l);
}

std::optional<Failure> Window::Impl::run(Opening opening) {
    failure.reset();
    large.reset();
    ++turn;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(com)) return Failure{"Windows' COM didn't start (" + hex(com) + ")"};
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    LPWSTR version = nullptr;
    const HRESULT found = GetAvailableCoreWebView2BrowserVersionString(nullptr, &version);
    const bool missing = FAILED(found) || !version;
    CoTaskMemFree(version);
    if (missing) {
        CoUninitialize();
        return Failure{
            "this PC has no WebView2, the part of Windows that shows it: install it from "
            "https://developer.microsoft.com/microsoft-edge/webview2/"};
    }

    const HINSTANCE program = GetModuleHandleW(nullptr);
    WNDCLASSEXW look{};
    look.cbSize = sizeof(look);
    look.lpfnWndProc = received;
    look.hInstance = program;
    look.hIcon = LoadIconW(program, MAKEINTRESOURCEW(kIcon));
    look.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(kArrow));
    look.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    look.lpszClassName = kClass;
    RegisterClassExW(&look);
    const int dpi = static_cast<int>(GetDpiForSystem());
    const HWND made =
        CreateWindowExW(0, kClass, kTitle, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                        MulDiv(kWidth, dpi, 96), MulDiv(kHeight, dpi, 96), nullptr, nullptr, program, this);
    if (!made) {
        const HRESULT why = HRESULT_FROM_WIN32(GetLastError());
        CoUninitialize();
        return Failure{"Windows didn't open it (" + hex(why) + ")"};
    }
    window = made;
    // As the program was asked to start: EuroScope starts it minimised, without the focus.
    ShowWindow(made, SW_SHOWDEFAULT);
    // Windows may take a program's first `ShowWindow` as that whatever it says, so this is a second one.
    if (opening == Opening::InSight) ShowWindow(made, SW_SHOWNORMAL);
    openPage();
    // A poke may have come before there was a window to tell.
    pass();

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    window = nullptr;
    if (controller) controller->Close();
    page = {};
    controller = {};
    environment = {};
    SetWindowLongPtrW(made, GWLP_USERDATA, 0);
    DestroyWindow(made);
    CoUninitialize();
    return failure;
}

void Window::Impl::openPage() {
    const auto done = callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT,
                               ICoreWebView2Environment*>(
        [this, mine = turn](HRESULT result, ICoreWebView2Environment* given) {
            // For a window closed before its page was ready.
            if (mine != turn) return;
            if (FAILED(result) || !given) return fail("WebView2 didn't start", result);
            environment = Com<ICoreWebView2Environment>::sharing(given);
            const auto opened = callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT,
                                         ICoreWebView2Controller*>(
                [this, mine](HRESULT outcome, ICoreWebView2Controller* view) {
                    if (mine != turn) {
                        if (view) view->Close();
                        return;
                    }
                    if (FAILED(outcome) || !view) return fail("WebView2 didn't open the page", outcome);
                    gotController(view);
                });
            const HRESULT asked = environment->CreateCoreWebView2Controller(window, opened.get());
            if (FAILED(asked)) fail("WebView2 didn't open the page", asked);
        });
    const HRESULT asked =
        CreateCoreWebView2EnvironmentWithOptions(nullptr, dataFolder.c_str(), nullptr, done.get());
    if (FAILED(asked)) fail("WebView2 didn't start", asked);
}

void Window::Impl::gotController(ICoreWebView2Controller* given) {
    controller = Com<ICoreWebView2Controller>::sharing(given);
    const HRESULT got = controller->get_CoreWebView2(page.out());
    if (FAILED(got) || !page) return fail("WebView2 didn't open the page", got);
    setUp();
    fit();
    setShown();
    show();
    SetTimer(window, kTimer, kSecondMs, nullptr);
}

// The page is ours, and nothing else is to be shown or opened in its place.
void Window::Impl::setUp() {
    Com<ICoreWebView2Settings> settings;
    page->get_Settings(settings.out());
    if (settings) {
        settings->put_AreDevToolsEnabled(FALSE);
        settings->put_AreDefaultContextMenusEnabled(FALSE);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_IsZoomControlEnabled(FALSE);
        settings->put_AreHostObjectsAllowed(FALSE);
    }
    // Such as F5 and Ctrl+P.
    if (const auto keys = settings.as<ICoreWebView2Settings3>())
        keys->put_AreBrowserAcceleratorKeysEnabled(FALSE);

    EventRegistrationToken token{};
    page->add_NavigationStarting(
        callback<ICoreWebView2NavigationStartingEventHandler, ICoreWebView2*,
                 ICoreWebView2NavigationStartingEventArgs*>([](ICoreWebView2*,
                                                               ICoreWebView2NavigationStartingEventArgs* to) {
            LPWSTR address = nullptr;
            to->get_Uri(&address);
            // How NavigateToString names the page it is given.
            const std::wstring uri = address ? address : L"";
            CoTaskMemFree(address);
            if (!uri.starts_with(L"data:") && uri != L"about:blank") to->put_Cancel(TRUE);
        }).get(),
        &token);
    page->add_NewWindowRequested(
        callback<ICoreWebView2NewWindowRequestedEventHandler, ICoreWebView2*,
                 ICoreWebView2NewWindowRequestedEventArgs*>(
            [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* asked) { asked->put_Handled(TRUE); })
            .get(),
        &token);
    page->add_WebMessageReceived(
        callback<ICoreWebView2WebMessageReceivedEventHandler, ICoreWebView2*,
                 ICoreWebView2WebMessageReceivedEventArgs*>(
            [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* message) {
                LPWSTR text = nullptr;
                message->TryGetWebMessageAsString(&text);
                const std::string said = text ? narrow(text) : "";
                CoTaskMemFree(text);
                if (said == kSmall || said == kLarge) return resize(said == kSmall);
                if (said.starts_with(kColours)) return colourFrame(said.ends_with(" dark"));
                if (!said.empty()) events.received(said);
                pass();
            })
            .get(),
        &token);
    page->add_ProcessFailed(
        callback<ICoreWebView2ProcessFailedEventHandler, ICoreWebView2*,
                 ICoreWebView2ProcessFailedEventArgs*>([this](ICoreWebView2*,
                                                              ICoreWebView2ProcessFailedEventArgs* what) {
            COREWEBVIEW2_PROCESS_FAILED_KIND kind{};
            what->get_ProcessFailedKind(&kind);
            if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED)
                return fail("WebView2 stopped", E_FAIL);
            // WebView2 starts its other processes again by itself, but the page's comes back empty.
            if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) show();
        }).get(),
        &token);
}

void Window::Impl::fit() {
    if (!controller) return;
    RECT inside;
    GetClientRect(window, &inside);
    controller->put_Bounds(inside);
}

// The window keeps its top left corner. (`small` is a macro in Windows' headers.)
void Window::Impl::resize(bool shrink) {
    if (IsZoomed(window)) ShowWindow(window, SW_RESTORE);
    const UINT dpi = GetDpiForWindow(window);
    const auto pixels = [&](int at96) { return MulDiv(at96, static_cast<int>(dpi), 96); };
    RECT now;
    GetWindowRect(window, &now);
    SIZE to = large.value_or(SIZE{pixels(kWidth), pixels(kHeight)});
    if (shrink) {
        large = SIZE{now.right - now.left, now.bottom - now.top};
        RECT frame{0, 0, pixels(kSmallWidth), pixels(kSmallHeight)};
        AdjustWindowRectExForDpi(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
        to = {frame.right - frame.left, frame.bottom - frame.top};
    }
    SetWindowPos(window, nullptr, 0, 0, to.cx, to.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// Windows before 10 20H1 has no dark frame, and says so, which changes nothing.
void Window::Impl::colourFrame(bool dark) {
    const BOOL on = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &on, sizeof(on));
}

// A minimised window's page is put to sleep, so that it costs the sim next to nothing.
void Window::Impl::setShown() {
    if (!controller || !page) return;
    const bool open = !IsIconic(window);
    controller->put_IsVisible(open ? TRUE : FALSE);  // which also wakes it
    pass();
    if (open) return;
    const auto asleep =
        callback<ICoreWebView2TrySuspendCompletedHandler, HRESULT, BOOL>([](HRESULT, BOOL) {});
    if (const auto sleeper = page.as<ICoreWebView2_3>()) sleeper->TrySuspend(asleep.get());
}

std::optional<std::uint64_t> Window::Impl::pageBytes() const {
    const auto processes = environment.as<ICoreWebView2Environment8>();
    Com<ICoreWebView2ProcessInfoCollection> list;
    if (!processes || FAILED(processes->GetProcessInfos(list.out())) || !list) return std::nullopt;
    UINT32 count = 0;
    list->get_Count(&count);
    std::uint64_t bytes = 0;
    for (UINT32 i = 0; i < count; ++i) {
        Com<ICoreWebView2ProcessInfo> info;
        INT32 id = 0;
        if (FAILED(list->GetValueAtIndex(i, info.out())) || FAILED(info->get_ProcessId(&id))) continue;
        bytes += memoryOf(static_cast<DWORD>(id)).value_or(0);
    }
    return bytes;
}

void Window::Impl::second() { events.everySecond({.shown = shown(), .pageBytes = pageBytes()}); }

void Window::Impl::pass() {
    poked = false;
    if (!events.wanted()) return PostQuitMessage(0);
    if (!page) return;
    for (const std::string& message : events.take(shown())) page->PostWebMessageAsJson(wide(message).c_str());
}

LRESULT Window::Impl::handle(HWND from, UINT message, WPARAM w, LPARAM l) {
    switch (message) {
        case WM_SIZE:
            if (w != SIZE_MINIMIZED) fit();
            setShown();
            return 0;
        case WM_MOVE:
            if (controller) controller->NotifyParentWindowPositionChanged();
            return 0;
        case WM_SETFOCUS:
            if (controller) controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            return 0;
        case WM_DPICHANGED: {
            const RECT& to = *reinterpret_cast<const RECT*>(l);
            SetWindowPos(from, nullptr, to.left, to.top, to.right - to.left, to.bottom - to.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_TIMER:
            second();
            return 0;
        case WM_CLOSE:
            // The app gives the camera back first, then no longer wants the window.
            ShowWindow(from, SW_HIDE);
            pass();
            events.closed();
            return 0;
        case kPokeMessage:
            pass();
            return 0;
        default:
            return DefWindowProcW(from, message, w, l);
    }
}

Window::Window(std::filesystem::path dataFolder, Events events) : impl_(std::make_unique<Impl>()) {
    impl_->dataFolder = std::move(dataFolder);
    impl_->events = std::move(events);
}

Window::~Window() = default;

std::optional<Failure> Window::run(Opening opening) { return impl_->run(opening); }

void Window::poke() {
    const HWND window = impl_->window;
    if (window && !impl_->poked.exchange(true)) PostMessageW(window, kPokeMessage, 0, 0);
}

}  // namespace spyglass::window
