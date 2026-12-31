#include "spyglass/tcp/connector.h"

#include <utility>

#include "prepare.h"
#include "spyglass/sockets/platform.h"
#ifndef _WIN32
#include <poll.h>
#endif

namespace spyglass::tcp {

namespace {

using sockets::kNone;
using sockets::lastError;

#ifdef _WIN32
bool isUnderWay(int error) { return error == WSAEWOULDBLOCK; }
// Not WSAPoll, which before Windows 10 2004 never says that a connection failed.
bool isDecided(SOCKET s) {
    fd_set made, failed;
    FD_ZERO(&made);
    FD_ZERO(&failed);
    FD_SET(s, &made);
    FD_SET(s, &failed);
    const timeval now{};
    return select(0, nullptr, &made, &failed, &now) != 0;
}
#else
bool isUnderWay(int error) { return error == EINPROGRESS; }
bool isDecided(int s) {
    pollfd p{.fd = s, .events = POLLOUT, .revents = 0};
    return ::poll(&p, 1, 0) > 0;
}
#endif

int errorOf(sockets::Handle s) {
    int error = 0;
    sockets::Length length = sizeof error;
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length) != 0)
        return lastError();
    return error;
}

}  // namespace

Connector::~Connector() {
    cancel();
    if (started_) sockets::stop();
}

std::optional<Failed> Connector::start(std::uint16_t port) {
    cancel();
    if (!started_) {
        if (const int error = sockets::start(); error != 0) return Failed{error};
        started_ = true;
    }
    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    const sockaddr_in there = sockets::loopback(port);
    if (socket_ != kNone && prepareStream(socket_) && sockets::makeNonBlocking(socket_) &&
        (connect(socket_, reinterpret_cast<const sockaddr*>(&there), sizeof there) == 0 ||
         isUnderWay(lastError())))
        return std::nullopt;
    const Failed failed{lastError()};
    cancel();
    return failed;
}

std::variant<Empty, Stream, Failed> Connector::poll() {
    if (socket_ == kNone || !isDecided(socket_)) return Empty{};
    if (const int error = errorOf(socket_); error != 0) {
        cancel();
        return Failed{error};
    }
    return Stream(std::exchange(socket_, kNone));
}

void Connector::cancel() {
    if (socket_ != kNone) sockets::closeHandle(socket_);
    socket_ = kNone;
}

}  // namespace spyglass::tcp
