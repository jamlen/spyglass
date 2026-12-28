#pragma once

#include <cstdint>

/// Free of the system's headers, so that the adapters' own headers can include it.
namespace spyglass::sockets {

#ifdef _WIN32
using Handle = std::uintptr_t;  // SOCKET
#else
using Handle = int;
#endif
inline constexpr Handle kNone = static_cast<Handle>(-1);  // INVALID_SOCKET

}  // namespace spyglass::sockets
