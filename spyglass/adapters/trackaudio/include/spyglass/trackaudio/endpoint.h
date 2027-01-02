#pragma once

#include <cstdint>

namespace spyglass::trackaudio {

/// The TCP port and path TrackAudio serves its WebSocket on.
inline constexpr std::uint16_t kPort = 49080;
inline constexpr const char* kPath = "/ws";

}  // namespace spyglass::trackaudio
