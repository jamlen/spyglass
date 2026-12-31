#pragma once

#include "spyglass/sockets/platform.h"

namespace spyglass::tcp {

/// Makes writing to a connection the other end closed fail, and not end Spyglass with SIGPIPE.
inline bool prepareStream([[maybe_unused]] sockets::Handle s) {
#ifdef __APPLE__
    const int on = 1;
    return setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on) == 0;
#else
    return true;  // Windows has no such signal, and Linux is told with each write.
#endif
}

}  // namespace spyglass::tcp
