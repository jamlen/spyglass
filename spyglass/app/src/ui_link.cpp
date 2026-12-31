#include "spyglass/app/ui_link.h"

#include <algorithm>
#include <utility>

#include "spyglass/link/link.h"
#include "spyglass/protocol/schemas.h"

namespace spyglass::app {

void UiLink::say(const std::string& line, WallClock::time_point at) {
    {
        const std::lock_guard lock(mutex_);
        lines_.push_back(
            {.at = std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count(),
             .text = line});
        if (lines_.size() > kMostLines) lines_.pop_front();
        unsent_ = std::min(unsent_ + 1, lines_.size());
        if (!shown_) return;
    }
    news_();
}

void UiLink::send(const protocol::UiState& state) {
    std::string text = link::encode(state);
    {
        const std::lock_guard lock(mutex_);
        state_ = std::move(text);
        stateNew_ = true;
        if (!shown_) return;
    }
    news_();
}

std::vector<std::string> UiLink::requests() {
    const std::lock_guard lock(mutex_);
    return std::exchange(requests_, {});
}

bool UiLink::shown() {
    const std::lock_guard lock(mutex_);
    return shown_;
}

void UiLink::received(std::string message) {
    const std::lock_guard lock(mutex_);
    if (message != "ready") {
        requests_.push_back(std::move(message));
        return;
    }
    ready_ = true;
    logged_ = false;
    stateNew_ = !state_.empty();
}

std::vector<std::string> UiLink::take(bool shown) {
    protocol::UiLog log{.fresh = false,
                        .lines = {},
                        .type = protocol::UiLogType::UI_LOG,
                        .v = protocol::schema::kLinkVersion};
    std::vector<std::string> out;
    {
        const std::lock_guard lock(mutex_);
        shown_ = shown && ready_;
        if (!shown_) return {};
        log.fresh = !std::exchange(logged_, true);
        const auto wanted = log.fresh ? lines_.size() : unsent_;
        log.lines.assign(lines_.end() - static_cast<std::ptrdiff_t>(wanted), lines_.end());
        unsent_ = 0;
        if (std::exchange(stateNew_, false)) out.push_back(state_);
    }
    if (log.fresh || !log.lines.empty()) out.push_back(link::encode(log));
    return out;
}

}  // namespace spyglass::app
