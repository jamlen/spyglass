#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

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
    /// The user closed it. It has gone from the screen, and `run` goes on until `Window::close`.
    std::function<void()> closed;
    /// Once a second from when the page is ready. The answer, JSON, goes to the page if the window is shown.
    std::function<std::string(const Health&)> everySecond;
};

/// The window. One at a time.
class Window {
  public:
    /// The web view keeps its own files in `dataFolder`, where the system lets it be chosen.
    Window(std::filesystem::path dataFolder, Events events);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    /// Opens the window and runs it until `close`. Call it once, on the program's main thread, the only one
    /// macOS allows windows on. A failure means there is no window, or no longer.
    std::optional<Failure> run();

    /// Takes the window away and ends `run`. For any thread, and at any time.
    void close();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace spyglass::window
