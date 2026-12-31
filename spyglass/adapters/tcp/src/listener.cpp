#include "spyglass/tcp/listener.h"

#include <utility>

#include "prepare.h"
#include "spyglass/sockets/platform.h"

namespace spyglass::tcp {

namespace {

using sockets::isEmpty;
using sockets::kNone;
using sockets::lastError;

#ifdef _WIN32
constexpr int kEndOfWriting = SD_SEND;
constexpr int kSendFlags = 0;
// The connection was reset before it was accepted.
bool isGone(int error) { return error == WSAECONNRESET; }
bool isInterrupted(int) { return false; }
// Without it another program could listen on the same port too.
bool preparePort(SOCKET s) {
    const BOOL on = TRUE;
    return setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&on), sizeof on) == 0;
}
#else
constexpr int kEndOfWriting = SHUT_WR;
bool isGone(int error) { return error == ECONNABORTED; }
bool isInterrupted(int error) { return error == EINTR; }
// Without it Spyglass couldn't listen for a minute after a restart. It doesn't let two programs share.
bool preparePort(int s) {
    const int on = 1;
    return setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) == 0;
}
#ifdef __APPLE__
constexpr int kSendFlags = 0;
#else
constexpr int kSendFlags = MSG_NOSIGNAL;
#endif
#endif

}  // namespace

Stream::~Stream() {
    if (socket_ == kNone) return;
    shutdown(socket_, kEndOfWriting);
    sockets::closeHandle(socket_);
}

Stream::Stream(Stream&& other) noexcept : socket_(std::exchange(other.socket_, kNone)) {}

Stream& Stream::operator=(Stream&& other) noexcept {
    std::swap(socket_, other.socket_);
    return *this;
}

std::variant<Empty, std::string, Closed> Stream::read(std::size_t maxBytes) {
    std::string buffer(maxBytes, '\0');
    for (;;) {
        const auto n = recv(socket_, buffer.data(), static_cast<sockets::Size>(buffer.size()), 0);
        if (n > 0) {
            buffer.resize(static_cast<std::size_t>(n));
            return buffer;
        }
        if (n < 0 && isInterrupted(lastError())) continue;
        if (n < 0 && isEmpty(lastError())) return Empty{};
        return Closed{};
    }
}

std::optional<std::size_t> Stream::write(std::string_view bytes) {
    for (;;) {
        const auto n = send(socket_, bytes.data(), static_cast<sockets::Size>(bytes.size()), kSendFlags);
        if (n >= 0) return static_cast<std::size_t>(n);
        if (isInterrupted(lastError())) continue;
        if (isEmpty(lastError())) return 0;
        return std::nullopt;
    }
}

bool isHome(std::uint32_t address) {
    const auto in = [&](std::uint32_t network, int bits) { return (address ^ network) >> (32 - bits) == 0; };
    return in(0x7F000000, 8) || in(0x0A000000, 8) || in(0xAC100000, 12) || in(0xC0A80000, 16) ||
           in(0xA9FE0000, 16) || in(0x64400000, 10);
}

std::optional<std::string> homeAddress() {
    if (sockets::start() != 0) return std::nullopt;
    std::optional<std::string> found;
    // Connecting a UDP socket sends nothing: it only has the system pick the address it would send from.
    const sockets::Handle s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s != kNone) {
        // Common home routers come first, as with a VPN on, the way to the internet isn't the home network.
        for (const std::uint32_t towards : {0xC0A80101U, 0xC0A80001U, 0x0A000001U, 0x08080808U}) {
            sockaddr_in there = sockets::loopback(53);
            there.sin_addr.s_addr = htonl(towards);
            sockaddr_in here{};
            sockets::Length length = sizeof here;
            if (connect(s, reinterpret_cast<const sockaddr*>(&there), sizeof there) != 0 ||
                getsockname(s, reinterpret_cast<sockaddr*>(&here), &length) != 0)
                continue;
            const std::uint32_t a = ntohl(here.sin_addr.s_addr);
            if (isHome(towards) && a >> 8 != towards >> 8) continue;
            if (a >> 24 == 127 || !isHome(a)) continue;
            found = std::to_string(a >> 24) + "." + std::to_string(a >> 16 & 255) + "." +
                    std::to_string(a >> 8 & 255) + "." + std::to_string(a & 255);
            break;
        }
        sockets::closeHandle(s);
    }
    sockets::stop();
    return found;
}

std::optional<Failed> Listener::open(std::uint16_t port, Reach reach) {
    close();
    if (const int error = sockets::start(); error != 0) return Failed{error};
    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in local = sockets::loopback(port);
    if (reach == Reach::HomeNetwork) local.sin_addr.s_addr = htonl(INADDR_ANY);
    if (socket_ != kNone && preparePort(socket_) &&
        bind(socket_, reinterpret_cast<const sockaddr*>(&local), sizeof local) == 0 &&
        listen(socket_, SOMAXCONN) == 0 && sockets::makeNonBlocking(socket_))
        return std::nullopt;
    const Failed failed{lastError()};
    if (socket_ == kNone) sockets::stop();
    close();
    return failed;
}

void Listener::close() {
    if (socket_ == kNone) return;
    sockets::closeHandle(socket_);
    sockets::stop();
    socket_ = kNone;
}

std::variant<Empty, Stream, Failed> Listener::accept() {
    for (;;) {
        sockaddr_in from{};
        sockets::Length length = sizeof from;
        const sockets::Handle accepted = ::accept(socket_, reinterpret_cast<sockaddr*>(&from), &length);
        if (accepted == kNone) {
            const int error = lastError();
            if (isGone(error) || isInterrupted(error)) continue;
            if (isEmpty(error)) return Empty{};
            return Failed{error};
        }
        if (!isHome(ntohl(from.sin_addr.s_addr))) {
            sockets::closeHandle(accepted);
            continue;
        }
        if (sockets::makeNonBlocking(accepted) && prepareStream(accepted)) return Stream(accepted);
        const Failed failed{lastError()};
        sockets::closeHandle(accepted);
        return failed;
    }
}

std::uint16_t Listener::port() const { return sockets::boundPort(socket_); }

}  // namespace spyglass::tcp
