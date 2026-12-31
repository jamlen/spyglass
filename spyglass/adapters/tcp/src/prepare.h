#pragma once

#include "spyglass/sockets/platform.h"
#ifndef _WIN32
#include <netinet/tcp.h>
#endif

namespace spyglass::tcp {

/// Has each message sent at once, and makes writing to a connection the other end closed fail, and not end
/// Spyglass with SIGPIPE.
inline bool prepareStream(sockets::Handle s) {
    // Otherwise a small message waits until the other end has confirmed the one before, which can take 200
    // ms. A refusal costs only that.
    const int now = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&now), sizeof now);
#ifdef __APPLE__
    const int on = 1;
    return setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on) == 0;
#else
    return true;  // Windows has no such signal, and Linux is told with each write.
#endif
}

}  // namespace spyglass::tcp
