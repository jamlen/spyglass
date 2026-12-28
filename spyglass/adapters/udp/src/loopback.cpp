#include "spyglass/udp/loopback.h"

#include "spyglass/sockets/platform.h"

namespace spyglass::udp {

namespace {

using sockets::isEmpty;
using sockets::kNone;
using sockets::lastError;
using sockets::Size;

// Nothing listens where an earlier datagram went. It says nothing about what is waiting here.
#ifdef _WIN32
bool isUnreachable(int error) { return error == WSAECONNRESET; }
#else
bool isUnreachable(int error) { return error == ECONNREFUSED || error == EINTR; }
#endif

}  // namespace

std::optional<Failed> Loopback::open(std::uint16_t port) {
    close();
    if (const int error = sockets::start(); error != 0) return Failed{error};
    socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const sockaddr_in local = sockets::loopback(port);
    if (socket_ == kNone || bind(socket_, reinterpret_cast<const sockaddr*>(&local), sizeof local) != 0 ||
        !sockets::makeNonBlocking(socket_)) {
        const Failed failed{lastError()};
        if (socket_ == kNone) sockets::stop();
        close();
        return failed;
    }
    return std::nullopt;
}

void Loopback::close() {
    if (socket_ == kNone) return;
    sockets::closeHandle(socket_);
    sockets::stop();
    socket_ = kNone;
}

std::optional<Failed> Loopback::send(std::string_view datagram, Peer to) {
    const sockaddr_in there = sockets::loopback(to.port);
    const Size size = static_cast<Size>(datagram.size());
    if (sendto(socket_, datagram.data(), size, 0, reinterpret_cast<const sockaddr*>(&there), sizeof there) <
        0)
        return Failed{lastError()};
    return std::nullopt;
}

Received Loopback::receive(std::size_t maxBytes) {
    // One byte more than allowed, as BSD sockets cut a longer datagram short without an error.
    std::string buffer(maxBytes + 1, '\0');
    const Size room = static_cast<Size>(buffer.size());
    for (;;) {
        sockaddr_in from{};
        sockets::Length fromLength = sizeof from;
        const auto n =
            recvfrom(socket_, buffer.data(), room, 0, reinterpret_cast<sockaddr*>(&from), &fromLength);
        if (n < 0) {
            const int error = lastError();
            if (isUnreachable(error)) continue;
            if (isEmpty(error)) return Empty{};
#ifdef _WIN32
            // Winsock fails a datagram too big for the buffer, and drops it, rather than returning it.
            if (error == WSAEMSGSIZE) return TooLarge{};
#endif
            return Failed{error};
        }
        if (from.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) continue;
        if (static_cast<std::size_t>(n) > maxBytes) return TooLarge{};
        buffer.resize(static_cast<std::size_t>(n));
        return Datagram{std::move(buffer), Peer{ntohs(from.sin_port)}};
    }
}

std::uint16_t Loopback::port() const { return sockets::boundPort(socket_); }

}  // namespace spyglass::udp
