#include "web_socket_server.h"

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

WebSocketServer::WebSocketServer(spdlog::logger& log, Client client) : log_(log), client_(std::move(client)) {
    const auto failed = listener_.open(client_.port);
    if (!failed) return;
    log_.error("[{}-LISTEN] can't listen on TCP port {}: {}", client_.id, client_.port, failed->error);
    failure_ = "[" + client_.id + "-LISTEN] the " + client_.name + " can't connect: TCP port " +
               std::to_string(client_.port) + " can't be used. Everything else works";
}

WebSocketServer::Polled WebSocketServer::poll(std::chrono::steady_clock::time_point now) {
    Polled polled;
    if (!listener_.isOpen()) return polled;
    const auto isOpen = [](const Peer& c) { return c.connection.state() == State::Open; };
    const bool wasOpen = std::any_of(clients_.begin(), clients_.end(), isOpen);
    acceptNew(now);
    for (std::size_t i = 0; i < clients_.size(); ++i) {
        Peer& client = clients_[i];
        const State before = client.connection.state();
        auto messages = read(client);
        if (before == State::Handshake && client.connection.state() == State::Open) {
            // It takes over (ADR 0014 rule 1): what the one before said no longer counts.
            for (Peer& other : clients_)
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
    std::erase_if(clients_, [&](Peer& client) {
        const State state = client.connection.state();
        return client.dead || (state == State::Closed && client.unsent.empty()) ||
               (state != State::Open && now - client.since > kHandshakeWait);
    });
    polled.closed = wasOpen && std::none_of(clients_.begin(), clients_.end(), isOpen);
    return polled;
}

void WebSocketServer::send(const std::string& text) {
    for (Peer& client : clients_) {
        client.connection.send(text);  // Only the open one takes it.
        write(client);
    }
}

void WebSocketServer::acceptNew(std::chrono::steady_clock::time_point now) {
    while (clients_.size() < kMaxClients) {
        auto accepted = listener_.accept();
        if (std::holds_alternative<tcp::Empty>(accepted)) return;
        if (const auto* failed = std::get_if<tcp::Failed>(&accepted)) {
            log_.error("[{}-ACCEPT] accept failed: {}", client_.id, failed->error);
            return;
        }
        clients_.push_back({std::move(std::get<tcp::Stream>(accepted)),
                            websocket::Connection(client_.origins),
                            now,
                            {},
                            false});
    }
}

std::vector<std::string> WebSocketServer::read(Peer& client) {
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
        client.dead = true;  // Closed or reset by the other end.
    }
    return messages;
}

void WebSocketServer::write(Peer& client) {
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
