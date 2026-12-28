#include "spyglass/session/ownership.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace spyglass::session::ownership {

namespace {

template <class... Fs>
struct Overloaded : Fs... {
    using Fs::operator()...;
};

template <class T>
bool is(const State& s) {
    return std::holds_alternative<T>(s);
}

// Holding the camera, or asked the sim for it.
bool engaged(const State& s) { return is<Acquiring>(s) || is<Tracking>(s) || is<Interrupted>(s); }

Transition stay(const State& s) { return {s, std::nullopt}; }

Transition to(State s, std::optional<CameraAction> action = std::nullopt) { return {std::move(s), action}; }

// Nothing for `Acquired`, which is never a loss. Throws for a value outside the enum, which an
// adapter casting a raw status could produce: falling through would read it as "acquired".
std::optional<LossReason> lossFor(CameraAvailability availability) {
    switch (availability) {
        case CameraAvailability::Acquired:
            return std::nullopt;
        case CameraAvailability::NotAcquired:
            return LossReason::NotAcquired;
        case CameraAvailability::AcquiredByOther:
            return LossReason::AcquiredByOther;
        case CameraAvailability::UserDisabled:
            return LossReason::UserDisabled;
    }
    throw std::invalid_argument("[CORE-OWN-1] no loss reason for camera availability " +
                                std::to_string(static_cast<int>(availability)));
}

Transition onStatus(const State& s, CameraAvailability availability) {
    if (!engaged(s)) return stay(s);
    const auto loss = lossFor(availability);
    if (!loss) return is<Acquiring>(s) ? to(Tracking{}) : stay(s);
    // The reply to subscribing can arrive before the reply to acquiring.
    if (is<Acquiring>(s) && availability == CameraAvailability::NotAcquired) return stay(s);
    return to(Lost{*loss});
}

Transition onRejected(const State& s, Clock::time_point at) {
    if (is<Acquiring>(s)) return to(Lost{LossReason::Refused});
    if (is<Tracking>(s)) return to(Interrupted{at, 1});
    if (const auto* i = std::get_if<Interrupted>(&s))
        return to(Interrupted{std::max(i->lastRejection, at), i->rejections + 1});
    // Late rejections of poses sent before a release or loss arrive after it.
    return stay(s);
}

Transition onTick(const State& s, Clock::time_point now) {
    const auto* i = std::get_if<Interrupted>(&s);
    if (i && now - i->lastRejection >= kQuietSpell) return to(Tracking{});
    return stay(s);
}

Transition onAcquire(const State& s) {
    if (is<Idle>(s) || is<Lost>(s)) return to(Acquiring{}, CameraAction::Acquire);
    return stay(s);
}

Transition onRelease(const State& s) {
    if (engaged(s)) return to(Idle{}, CameraAction::Release);
    // Releasing a camera Spyglass no longer holds only raises another rejection.
    if (is<Lost>(s)) return to(Idle{});
    return stay(s);
}

}  // namespace

Transition next(const State& state, const Event& event) {
    return std::visit(Overloaded{
                          [&](const AcquireRequested&) { return onAcquire(state); },
                          [&](const ReleaseRequested&) { return onRelease(state); },
                          [&](const PluginGone&) { return onRelease(state); },
                          [&](const StatusReceived& e) { return onStatus(state, e.availability); },
                          [&](const CameraRejected& e) { return onRejected(state, e.at); },
                          [&](const Tick& e) { return onTick(state, e.now); },
                          [&](const ViewChanged&) {
                              return engaged(state) ? to(Lost{LossReason::ViewChanged}) : stay(state);
                          },
                          [&](const SimDisconnected&) {
                              return is<Idle>(state) ? stay(state) : to(Lost{LossReason::SimDisconnected});
                          },
                      },
                      event);
}

PoseRate poseRate(const State& state) {
    if (is<Tracking>(state)) return PoseRate::EveryFrame;
    if (is<Interrupted>(state)) return PoseRate::Probe;
    return PoseRate::None;
}

}  // namespace spyglass::session::ownership
