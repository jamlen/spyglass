#pragma once

// For the adapters' .cpp files only: it includes the system's socket headers.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#endif

#include <cstddef>
#include <cstdint>

#include "spyglass/sockets/handle.h"

/// Winsock and BSD sockets behind the same names.
namespace spyglass::sockets {

#ifdef _WIN32
using Length = int;  // of an address
using Size = int;    // of a buffer
inline int lastError() { return WSAGetLastError(); }
inline bool isEmpty(int error) { return error == WSAEWOULDBLOCK; }
/// Winsock must be started before use; each start needs a `stop`. The error, or 0.
inline int start() {
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa);
}
inline void stop() { WSACleanup(); }
inline void closeHandle(Handle s) { closesocket(s); }
inline bool makeNonBlocking(Handle s) {
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}
#else
using Length = socklen_t;
using Size = std::size_t;
inline int lastError() { return errno; }
inline bool isEmpty(int error) { return error == EAGAIN || error == EWOULDBLOCK; }
inline int start() { return 0; }
inline void stop() {}
inline void closeHandle(Handle s) { ::close(s); }
inline bool makeNonBlocking(Handle s) {
    const int flags = fcntl(s, F_GETFL);
    return flags != -1 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0 && fcntl(s, F_SETFD, FD_CLOEXEC) == 0;
}
#endif

/// `port` on 127.0.0.1.
inline sockaddr_in loopback(std::uint16_t port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return a;
}

/// The port `s` is bound to; 0 when there is none.
inline std::uint16_t boundPort(Handle s) {
    sockaddr_in local{};
    Length length = sizeof local;
    if (s == kNone || getsockname(s, reinterpret_cast<sockaddr*>(&local), &length) != 0) return 0;
    return ntohs(local.sin_port);
}

}  // namespace spyglass::sockets
