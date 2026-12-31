#pragma once

#include <string_view>

namespace spyglass::window {

/// What the page says to have the window made small, showing only what the camera is on, and as large as it
/// was (ui/src/main.ts). Anything else it says is for the app.
inline constexpr std::string_view kSmall = "small", kLarge = "large";

/// How the page says what colours it has, for the window's frame: this, what was chosen (`system`, `light` or
/// `dark`), a space, and what that comes to (`light` or `dark`).
inline constexpr std::string_view kColours = "colours ";

}  // namespace spyglass::window
