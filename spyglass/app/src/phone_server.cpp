#include "spyglass/app/phone_server.h"

#include <algorithm>
#include <utility>
#include <variant>

#include "spyglass/link/link.h"
#include "spyglass/protocol/schemas.h"
#include "spyglass/websocket/request.h"

namespace spyglass::app {

namespace {

using State = websocket::Connection::State;

constexpr std::size_t kReadBytes = 4096;
constexpr std::size_t kMostRequests = 200;
constexpr auto kListenAgain = std::chrono::seconds(5);
constexpr auto kAddressEvery = std::chrono::seconds(5);
constexpr auto kPollEvery = std::chrono::milliseconds(15);

// What the page is allowed, which leaves out connecting anywhere until it is served from an address.
constexpr std::string_view kAllowed = "font-src data:";

// Whether `host` is a number and perhaps a port. A name could be another website's, pointed here (rule 5).
bool isNumeric(std::string_view host) {
    const std::string_view address = host.substr(0, host.find(':'));
    const std::string_view port = address.size() == host.size() ? "" : host.substr(address.size() + 1);
    const auto only = [](std::string_view s, std::string_view these) {
        return s.find_first_not_of(these) == std::string_view::npos;
    };
    return address.size() >= 7 && address.size() <= 15 && std::ranges::count(address, '.') == 3 &&
           only(address, "0123456789.") && port.size() <= 5 && only(port, "0123456789");
}

std::string response(const char* status, std::string_view type, std::string_view body) {
    std::string out = std::string("HTTP/1.1 ") + status + "\r\nContent-Type: ";
    out += type;
    out += "; charset=utf-8\r\nContent-Length: " + std::to_string(body.size()) +
           "\r\nCache-Control: no-store\r\nX-Frame-Options: DENY\r\nX-Content-Type-Options: nosniff"
           "\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n";
    out += body;
    return out;
}

std::string hex(std::uint32_t bits) {
    std::string out;
    for (int i = 28; i >= 0; i -= 4) out += "0123456789abcdef"[bits >> i & 15];
    return out;
}

}  // namespace

PhoneServer::PhoneServer(std::string_view page, Pairing::Random random, std::uint16_t port, tcp::Reach reach)
    : page_(page),
      port_(port),
      reach_(reach),
      run_(hex(random()) + hex(random())),
      pairing_(std::move(random)) {}

PhoneServer::~PhoneServer() {
    {
        const std::lock_guard lock(mutex_);
        stop_ = true;
    }
    turned_.notify_all();
    if (thread_.joinable()) thread_.join();
}

void PhoneServer::start() {
    thread_ = std::thread([this] {
        for (;;) {
            poll(Clock::now());
            std::unique_lock lock(mutex_);
            if (!on_) turned_.wait(lock, [&] { return stop_ || on_; });
            if (stop_ || turned_.wait_for(lock, kPollEvery, [&] { return stop_; })) return;
        }
    });
}

// --- For the camera's loop

PhoneStatus PhoneServer::status(Clock::time_point now) {
    const std::lock_guard lock(mutex_);
    // The PC can move to another network.
    if (on_ && now >= addressAt_) {
        addressAt_ = now + kAddressEvery;
        const auto home = tcp::homeAddress();
        address_ = home ? std::optional("http://" + *home + ":" + std::to_string(port_)) : std::nullopt;
    }
    return {.on = on_,
            .address = on_ ? address_ : std::nullopt,
            .code = on_ ? pairing_.code(now) : std::nullopt,
            .connected = connected_,
            .paired = static_cast<int>(pairing_.devices()),
            .failure = failure_};
}

void PhoneServer::turn(bool on) {
    {
        const std::lock_guard lock(mutex_);
        on_ = on;
        addressAt_ = {};
        failure_.reset();
        if (!on) pairing_.dropCode();
    }
    turned_.notify_all();
}

void PhoneServer::newCode(Clock::time_point now) {
    const std::lock_guard lock(mutex_);
    pairing_.newCode(now);
}

void PhoneServer::forget() {
    const std::lock_guard lock(mutex_);
    pairing_.forget();
    pairing_.dropCode();
}

bool PhoneServer::shown() {
    const std::lock_guard lock(mutex_);
    return connected_ > 0;
}

void PhoneServer::say(const std::string& line, WallClock::time_point at, Clock::time_point now) {
    const std::lock_guard lock(mutex_);
    if (const auto code = pairing_.code(now); code && line.find(*code) != std::string::npos) return;
    lines_.push_back(
        {.at = std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count(),
         .text = line});
    ++said_;
    if (lines_.size() > kMostLines) lines_.pop_front();
}

void PhoneServer::send(protocol::UiState state) {
    state.phone.reset();
    std::string text = link::encode(state);
    const std::lock_guard lock(mutex_);
    state_ = std::move(text);
    ++sent_;
}

std::vector<std::string> PhoneServer::requests() {
    const std::lock_guard lock(mutex_);
    return std::exchange(requests_, {});
}

std::string PhoneServer::setting() {
    const std::lock_guard lock(mutex_);
    return (on_ ? "on" : "off") + pairing_.kept();
}

void PhoneServer::restore(const std::string& setting) {
    const auto end = setting.find(' ');
    {
        const std::lock_guard lock(mutex_);
        pairing_.restore(end == std::string::npos ? "" : setting.substr(end));
    }
    turn(setting.substr(0, end) == "on");
}

// --- For the server's own thread

void PhoneServer::poll(Clock::time_point now) {
    bool on = false;
    {
        const std::lock_guard lock(mutex_);
        on = on_;
    }
    if (on) {
        listen(now);
    } else {
        peers_.clear();
        listener_.close();
        listenAt_ = {};
    }
    for (Peer& peer : peers_) {
        read(peer, now);
        tell(peer, now);
        write(peer, now);
    }
    std::erase_if(peers_, [&](const Peer& p) {
        return p.dead || (p.closing && p.unsent.empty()) || (p.key.empty() && now - p.since > kHelloWait) ||
               now - p.tookAt > kStuckFor;
    });
    const auto connected = std::ranges::count_if(peers_, [](const Peer& p) { return !p.key.empty(); });
    const std::lock_guard lock(mutex_);
    connected_ = static_cast<int>(connected);
    // Or the next device would start with a state from when the last one left.
    if (connected == 0) state_.clear();
}

void PhoneServer::listen(Clock::time_point now) {
    if (!listener_.isOpen() && now >= listenAt_) {
        listenAt_ = now + kListenAgain;
        const auto failed = listener_.open(port_, reach_);
        const std::lock_guard lock(mutex_);
        failure_ = failed ? std::optional("TCP port " + std::to_string(port_) + " can't be used (error " +
                                          std::to_string(failed->error) + ")")
                          : std::nullopt;
    }
    while (listener_.isOpen() && peers_.size() < kMostPeers) {
        auto accepted = listener_.accept();
        if (!std::holds_alternative<tcp::Stream>(accepted)) return;
        peers_.push_back({.stream = std::move(std::get<tcp::Stream>(accepted)),
                          .since = now,
                          .head = {},
                          .connection = std::nullopt,
                          .key = {},
                          .unsent = {},
                          .tookAt = now,
                          .stateAt = {}});
    }
}

void PhoneServer::read(Peer& peer, Clock::time_point now) {
    // Not for ever, or one device could keep the others waiting.
    for (int i = 0; i < 32 && !peer.dead; ++i) {
        const auto arrived = peer.stream.read(kReadBytes);
        if (std::holds_alternative<tcp::Empty>(arrived)) return;
        const auto* bytes = std::get_if<std::string>(&arrived);
        if (!bytes) {
            peer.dead = true;
        } else if (peer.connection) {
            for (const auto& message : peer.connection->received(*bytes)) take(peer, message, now);
        } else if (!peer.closing) {
            peer.head += *bytes;
            if (peer.head.size() > websocket::kMaxHandshake)
                peer.dead = true;
            else if (peer.head.find("\r\n\r\n") != std::string::npos)
                answer(peer, now);
        }
    }
}

void PhoneServer::answer(Peer& peer, Clock::time_point now) {
    const auto request = websocket::parseRequest(peer.head.substr(0, peer.head.find("\r\n\r\n")));
    if (request && isNumeric(request->host) && request->path == "/ws") {
        peer.connection.emplace(std::vector<std::string>{"http://" + request->host});
        for (const auto& message : peer.connection->received(std::exchange(peer.head, {})))
            take(peer, message, now);
        return;
    }
    peer.closing = true;
    if (!request) {
        peer.unsent = response("400 Bad Request", "text/plain", "Spyglass doesn't understand that.");
    } else if (!isNumeric(request->host)) {
        peer.unsent =
            response("403 Forbidden", "text/plain", "Open the address that Spyglass shows on your PC.");
    } else if (request->path != "/") {
        peer.unsent = response("404 Not Found", "text/plain", "There is nothing here.");
    } else {
        std::string page(page_);
        if (const auto at = page.find(kAllowed); at != std::string::npos)
            page.insert(at + kAllowed.size(), "; connect-src ws://" + request->host);
        peer.unsent = response("200 OK", "text/html", page);
    }
}

void PhoneServer::take(Peer& peer, const std::string& message, Clock::time_point now) {
    if (peer.closing || peer.dead) return;
    if (!peer.key.empty()) {
        const std::lock_guard lock(mutex_);
        if (requests_.size() < kMostRequests) requests_.push_back(message);
        return;
    }
    const auto parsed = link::parsePhoneHello(message);
    const auto* hello = std::get_if<protocol::PhoneHello>(&parsed);
    if (!hello) {
        peer.dead = true;
        return;
    }
    protocol::PhoneWelcome welcome{.key = std::nullopt,
                                   .refused = std::nullopt,
                                   .run = run_,
                                   .type = protocol::PhoneWelcomeType::PHONE_WELCOME,
                                   .v = protocol::schema::kLinkVersion};
    {
        const std::lock_guard lock(mutex_);
        if (hello->key && pairing_.knows(*hello->key)) {
            peer.key = *hello->key;
        } else if (hello->code) {
            const auto paired = pairing_.pair(*hello->code, now);
            if (const auto* key = std::get_if<std::string>(&paired))
                peer.key = *(welcome.key = *key);
            else
                welcome.refused = std::get<Pairing::Refused>(paired).why;
        } else {
            welcome.refused =
                "Spyglass on your PC doesn’t know this device. Type a new code to pair it again.";
        }
    }
    peer.connection->send(link::encode(welcome));
    peer.closing = peer.key.empty();
}

void PhoneServer::tell(Peer& peer, Clock::time_point now) {
    if (peer.key.empty() || !peer.unsent.empty() || peer.connection->state() != State::Open) return;
    const std::lock_guard lock(mutex_);
    if (!pairing_.knows(peer.key)) {
        peer.dead = true;
        return;
    }
    if (!state_.empty() && (peer.state != sent_ || now - peer.stateAt >= kStateAgain)) {
        peer.connection->send(state_);
        peer.state = sent_;
        peer.stateAt = now;
    }
    if (peer.line == said_) return;
    const auto wanted = std::min<std::uint64_t>(said_ - peer.line, lines_.size());
    peer.connection->send(link::encode(
        protocol::UiLog{.fresh = peer.line == 0,
                        .lines = {lines_.end() - static_cast<std::ptrdiff_t>(wanted), lines_.end()},
                        .type = protocol::UiLogType::UI_LOG,
                        .v = protocol::schema::kLinkVersion}));
    peer.line = said_;
}

void PhoneServer::write(Peer& peer, Clock::time_point now) {
    if (peer.connection) {
        peer.unsent += peer.connection->takeOutput();
        if (peer.connection->state() == State::Closed) peer.closing = true;
    }
    while (!peer.dead && !peer.unsent.empty()) {
        const auto taken = peer.stream.write(peer.unsent);
        if (!taken) {
            peer.dead = true;
        } else if (*taken == 0) {
            return;
        } else {
            peer.unsent.erase(0, *taken);
            peer.tookAt = now;
        }
    }
    peer.tookAt = now;
}

}  // namespace spyglass::app
