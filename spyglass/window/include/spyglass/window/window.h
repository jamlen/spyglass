#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/// Spyglass's window (ADR 0021): a page built into the program, in the system's own web view. What the page
/// shows and asks for is the app's; this only opens the window and passes messages.
namespace spyglass::window {

/// Why the window can't be shown, for the user.
struct Failure {
    std::string detail;
};

/// How the window is doing.
struct Health {
    /// Whether it is open, not minimised.
    bool shown = true;
    /// The memory the web view's own processes hold, where the system tells.
    std::optional<std::uint64_t> pageBytes;
};

/// What the window tells the app, on the thread that called `Window::run`.
struct Events {
    /// Whether the window is to stay open. Asked after `poke`.
    std::function<bool()> wanted;
    /// The user closed it. It has gone from the screen, and `run` goes on until it isn't
    /// `wanted`.
    std::function<void()> closed;
    /// The page said something.
    std::function<void(std::string)> received;
    /// Gives the messages for the page, JSON: after `poke`, after the page said something, and when the
    /// window is shown again or minimised.
    std::function<std::vector<std::string>(bool shown)> take;
    /// Once a second.
    std::function<void(const Health&)> everySecond;
};

/// How the window comes up.
enum class Opening {
    /// As the program was asked to start: minimised perhaps.
    AsStarted,
    /// Where the user sees it.
    InSight,
};

/// The window. One at a time.
class Window {
  public:
    /// The web view keeps its own files in `dataFolder`, where the system lets it be chosen.
    Window(std::filesystem::path dataFolder, Events events);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    /// Opens the window and runs it until it isn't `wanted`; it can be opened again after. Only on the
    /// program's main thread, the only one macOS allows windows on. A failure means there is no window, or
    /// no longer.
    std::optional<Failure> run(Opening opening);

    /// Has the window ask `wanted`, and `take` for messages, soon. For any thread, and at any time.
    void poke();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace spyglass::window
