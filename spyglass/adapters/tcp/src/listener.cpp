#include "spyglass/tcp/listener.h"

#include <utility>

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
bool prepareStream(SOCKET) { return true; }
#else
constexpr int kEndOfWriting = SHUT_WR;
bool isGone(int error) { return error == ECONNABORTED; }
bool isInterrupted(int error) { return error == EINTR; }
// Without it Spyglass couldn't listen for a minute after a restart. It doesn't let two programs share.
bool preparePort(int s) {
    const int on = 1;
    return setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) == 0;
}
// Writing to a connection the browser closed must fail, not end Spyglass with SIGPIPE.
#ifdef __APPLE__
constexpr int kSendFlags = 0;
bool prepareStream(int s) {
    const int on = 1;
    return setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on) == 0;
}
#else
constexpr int kSendFlags = MSG_NOSIGNAL;
bool prepareStream(int) { return true; }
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

std::optional<Failed> Listener::open(std::uint16_t port) {
    close();
    if (const int error = sockets::start(); error != 0) return Failed{error};
    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    const sockaddr_in local = sockets::loopback(port);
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
        const sockets::Handle accepted = ::accept(socket_, nullptr, nullptr);
        if (accepted == kNone) {
            const int error = lastError();
            if (isGone(error) || isInterrupted(error)) continue;
            if (isEmpty(error)) return Empty{};
            return Failed{error};
        }
        if (sockets::makeNonBlocking(accepted) && prepareStream(accepted)) return Stream(accepted);
        const Failed failed{lastError()};
        sockets::closeHandle(accepted);
        return failed;
    }
}

std::uint16_t Listener::port() const { return sockets::boundPort(socket_); }

}  // namespace spyglass::tcp
