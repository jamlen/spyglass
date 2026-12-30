#pragma once

#include <string_view>

namespace spyglass::window {

/// What the page says to have the window made small, showing only what the camera is on, and as large as it
/// was (ui/src/main.ts). Anything else it says is for the app.
inline constexpr std::string_view kSmall = "small", kLarge = "large";

}  // namespace spyglass::window
