// Linux's comes later, in the user's browser (ADR 0021 rule 3).
#include "spyglass/window/window.h"

namespace spyglass::window {

struct Window::Impl {};

Window::Window(std::filesystem::path, Events) {}
Window::~Window() = default;
std::optional<Failure> Window::run() { return Failure{"there is no window on Linux yet"}; }
void Window::poke() {}
void Window::close() {}

}  // namespace spyglass::window
