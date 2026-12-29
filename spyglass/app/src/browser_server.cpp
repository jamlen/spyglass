#include "browser_server.h"

#include <algorithm>
#include <iterator>
#include <utility>
#include <variant>

namespace spyglass::app {

namespace {

using State = websocket::Connection::State;

// Any web page can connect, so those that never finish a handshake are few and don't stay.
constexpr std::size_t kMaxClients = 8;
constexpr auto kHandshakeWait = std::chrono::seconds(3);
constexpr std::size_t kReadBytes = 4096;

}  // namespace

BrowserServer::BrowserServer(spdlog::logger& log) : log_(log) {
    const auto failed = listener_.open(kPort);
    if (!failed) return;
    log_.error("[BROWSER-LISTEN] can't listen on TCP port {}: {}", kPort, failed->error);
    failure_ = "[BROWSER-LISTEN] the browser extension can't connect: TCP port " + std::to_string(kPort) +
               " can't be used. Everything else works";
}

BrowserServer::Polled BrowserServer::poll(std::chrono::steady_clock::time_point now) {
    Polled polled;
    if (!listener_.isOpen()) return polled;
    const auto isOpen = [](const Client& c) { return c.connection.state() == State::Open; };
    const bool wasOpen = std::any_of(clients_.begin(), clients_.end(), isOpen);
    acceptNew(now);
    for (std::size_t i = 0; i < clients_.size(); ++i) {
        Client& client = clients_[i];
        const State before = client.connection.state();
        auto messages = read(client);
        if (before == State::Handshake && client.connection.state() == State::Open) {
            // It takes over (ADR 0014 rule 1): what the one before said no longer counts.
            for (Client& other : clients_)
                if (&other != &client && isOpen(other)) other.dead = true;
            polled.messages.clear();
        }
        if (!client.dead)
            polled.messages.insert(polled.messages.end(), std::make_move_iterator(messages.begin()),
                                   std::make_move_iterator(messages.end()));
        if (client.connection.state() == State::Closed && before != State::Closed &&
            !client.connection.failure().empty())
            log_.error("{}", client.connection.failure());
        write(client);
    }
    std::erase_if(clients_, [&](Client& client) {
        const State state = client.connection.state();
        return client.dead || (state == State::Closed && client.unsent.empty()) ||
               (state != State::Open && now - client.since > kHandshakeWait);
    });
    polled.closed = wasOpen && std::none_of(clients_.begin(), clients_.end(), isOpen);
    return polled;
}

void BrowserServer::send(const std::string& text) {
    for (Client& client : clients_) {
        client.connection.send(text);  // Only the open one takes it.
        write(client);
    }
}

void BrowserServer::acceptNew(std::chrono::steady_clock::time_point now) {
    while (clients_.size() < kMaxClients) {
        auto accepted = listener_.accept();
        if (std::holds_alternative<tcp::Empty>(accepted)) return;
        if (const auto* failed = std::get_if<tcp::Failed>(&accepted)) {
            log_.error("[BROWSER-ACCEPT] accept failed: {}", failed->error);
            return;
        }
        clients_.push_back({std::move(std::get<tcp::Stream>(accepted)),
                            websocket::Connection(
                                std::vector<std::string>(kExtensionOrigins.begin(), kExtensionOrigins.end())),
                            now,
                            {},
                            false});
    }
}

std::vector<std::string> BrowserServer::read(Client& client) {
    std::vector<std::string> messages;
    while (!client.dead && client.connection.state() != State::Closed) {
        const auto arrived = client.stream.read(kReadBytes);
        if (std::holds_alternative<tcp::Empty>(arrived)) break;
        if (const auto* bytes = std::get_if<std::string>(&arrived)) {
            auto more = client.connection.received(*bytes);
            messages.insert(messages.end(), std::make_move_iterator(more.begin()),
                            std::make_move_iterator(more.end()));
            continue;
        }
        client.dead = true;  // Closed or reset by the browser.
    }
    return messages;
}

void BrowserServer::write(Client& client) {
    client.unsent += client.connection.takeOutput();
    while (!client.dead && !client.unsent.empty()) {
        const auto taken = client.stream.write(client.unsent);
        if (!taken) {
            client.dead = true;
        } else if (*taken == 0) {
            return;
        } else {
            client.unsent.erase(0, *taken);
        }
    }
}

}  // namespace spyglass::app
