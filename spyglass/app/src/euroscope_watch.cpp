#include "spyglass/app/euroscope_watch.h"

#include <algorithm>
#include <utility>

namespace spyglass::app {

EuroScopeWatch::EuroScopeWatch(std::optional<std::uint32_t> startedBy, Open open) : open_(std::move(open)) {
    if (startedBy) euroScopes_.emplace(*startedBy, open_(*startedBy));
}

void EuroScopeWatch::heard(std::uint32_t process) {
    if (euroScopes_.empty() || euroScopes_.contains(process)) return;
    euroScopes_.emplace(process, open_(process));
}

bool EuroScopeWatch::allClosed() const {
    return !euroScopes_.empty() &&
           std::ranges::all_of(euroScopes_, [](const auto& euroScope) { return euroScope.second(); });
}

}  // namespace spyglass::app
