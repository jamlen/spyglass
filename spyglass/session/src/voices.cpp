#include "spyglass/session/voices.h"

#include <algorithm>
#include <tuple>

namespace spyglass::session {

void Voices::heard(const Transmission& t, Clock::time_point now) {
    const auto call = std::ranges::find(calls_, t.callsign, &Call::callsign);
    if (t.began) {
        if (call == calls_.end())
            calls_.push_back({.callsign = t.callsign, .beganAt = now, .on = {t.frequencyHz}});
        else {
            if (!call->talking()) call->beganAt = now;
            call->on.insert(t.frequencyHz);
        }
        return;
    }
    // One that `forget` dropped still ends.
    if (call == calls_.end() || call->on.erase(t.frequencyHz) == 0) return;
    if (!call->talking()) call->endedAt = now;
}

std::optional<rig::Callsign> Voices::next(const std::optional<rig::Callsign>& following,
                                          const std::function<bool(const rig::Callsign&)>& canSee,
                                          Clock::time_point now) {
    std::erase_if(calls_, [&](const Call& c) {
        return c.talking() ? now - c.beganAt > kVoiceLongest : now - c.endedAt > kVoiceWait;
    });
    if (movedAt_ && now - *movedAt_ < std::chrono::duration<double>(staySeconds_)) return std::nullopt;
    const Call* best = nullptr;
    for (const Call& c : calls_) {
        if (c.callsign == following) {
            if (c.talking()) return std::nullopt;
            continue;
        }
        const auto rank = [](const Call& x) { return std::tuple(x.talking(), x.beganAt); };
        if ((!best || rank(c) > rank(*best)) && canSee(c.callsign)) best = &c;
    }
    if (!best) return std::nullopt;
    movedAt_ = now;
    return best->callsign;
}

}  // namespace spyglass::session
