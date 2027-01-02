#include "spyglass/websocket/link.h"

#include <iterator>
#include <random>
#include <utility>
#include <variant>

namespace spyglass::websocket {

namespace {

using State = Client::State;

constexpr std::size_t kReadBytes = 4096;

}  // namespace

Link::Polled Link::poll(bool wanted, Clock::time_point now) {
    Polled polled;
    if (!wanted) {
        disconnect();
        connected_.reset();
        retryAt_.reset();
        return polled;
    }
    if (!stream_ && !connector_.trying()) {
        if (retryAt_ && now < *retryAt_) return polled;
        begin(now);
    }
    if (!stream_) {
        auto made = connector_.poll();
        if (std::holds_alternative<tcp::Failed>(made)) {
            lost(now);
            return polled;
        }
        if (auto* stream = std::get_if<tcp::Stream>(&made)) {
            stream_ = std::move(*stream);
            client_.emplace("127.0.0.1:" + std::to_string(port_), path_,
                            [] { return static_cast<std::uint32_t>(std::random_device{}()); });
        }
    }
    if (stream_) {
        read(polled);
        write();
        polled.failure = client_->failure();
        if (client_->state() == State::Open) connected_ = true;
    }
    const bool late = (!client_ || client_->state() == State::Handshake) && now - triedAt_ > kPatience;
    if (late || dead_ || (client_ && client_->state() == State::Closed)) lost(now);
    return polled;
}

void Link::send(std::string_view text) {
    if (client_) client_->send(text);
}

void Link::begin(Clock::time_point now) {
    triedAt_ = now;
    if (connector_.start(port_)) lost(now);
}

void Link::read(Polled& polled) {
    while (!dead_) {
        const auto got = stream_->read(kReadBytes);
        if (std::holds_alternative<tcp::Empty>(got)) return;
        if (const auto* bytes = std::get_if<std::string>(&got)) {
            auto messages = client_->received(*bytes);
            polled.messages.insert(polled.messages.end(), std::make_move_iterator(messages.begin()),
                                   std::make_move_iterator(messages.end()));
            continue;
        }
        dead_ = true;
    }
}

void Link::write() {
    unsent_ += client_->takeOutput();
    while (!dead_ && !unsent_.empty()) {
        const auto taken = stream_->write(unsent_);
        if (!taken) dead_ = true;
        if (!taken || *taken == 0) return;
        unsent_.erase(0, *taken);
    }
}

void Link::lost(Clock::time_point now) {
    disconnect();
    connected_ = false;
    retryAt_ = now + kRetry;
}

void Link::disconnect() {
    if (stream_ && client_) {
        client_->close();
        write();
    }
    connector_.cancel();
    client_.reset();
    stream_.reset();
    unsent_.clear();
    dead_ = false;
}

}  // namespace spyglass::websocket
