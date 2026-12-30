#include "spyglass/xplane/plugin_core.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

#include "spyglass/protocol/schemas.h"
#include "spyglass/rig/wingspans.h"
#include "spyglass/sim/report.h"

namespace spyglass::xplane {

namespace {

rig::GeoPoint position(const protocol::View& v) { return {v.latDeg, v.lonDeg, v.altM}; }

}  // namespace

rig::Airframe tcasAirframe(std::string_view icaoType) {
    rig::Airframe airframe{rig::icaoTypeDesignator(icaoType), std::nullopt};
    if (airframe.type) airframe.spanM = rig::wingspanOfType(*airframe.type);
    return airframe;
}

rig::GeoPoint aimPoint(rig::GeoPoint reported, std::optional<double> headingDeg,
                       std::optional<double> spanM) {
    return rig::aimOn(reported, headingDeg, spanM, kAimAboveSpan);
}

std::optional<double> viewWidthPerRange(double fieldOfViewDeg) {
    // NaN fails both comparisons.
    if (!(fieldOfViewDeg >= 1 && fieldOfViewDeg <= 170)) return std::nullopt;
    return 2 * std::tan(fieldOfViewDeg * std::numbers::pi / 360);
}

namespace {

constexpr double kRadPerDeg = std::numbers::pi / 180;

rig::Aim aimAlong(Local from, Local to) {
    const double dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    const double heading = std::atan2(dx, -dz) / kRadPerDeg;
    const double wrapped = heading < 0 ? heading + 360 : heading;
    return {wrapped >= 360 ? 0.0 : wrapped, std::atan2(dy, std::hypot(dx, dz)) / kRadPerDeg};
}

}  // namespace

rig::Aim localAim(rig::GeoPoint camera, rig::Aim aim, const ToLocal& toLocal) {
    const double h = aim.headingDeg * kRadPerDeg, p = aim.pitchDeg * kRadPerDeg;
    const rig::GeoPoint ahead =
        rig::fromEnu(camera, {kReframeM * std::cos(p) * std::sin(h), kReframeM * std::cos(p) * std::cos(h),
                              kReframeM * std::sin(p)});
    return aimAlong(toLocal(camera), toLocal(ahead));
}

rig::Aim worldAim(rig::GeoPoint camera, rig::Aim local, const ToLocal& toLocal) {
    // The local frame's axes at the camera, in the camera's own east-north-up frame, found by moving
    // along each of them: the inverse of the small rotation `localAim` applies.
    const Local origin = toLocal(camera);
    auto axis = [&](rig::Enu step) {
        const Local l = toLocal(rig::fromEnu(camera, step));
        return std::array<double, 3>{(l.x - origin.x) / kReframeM, (l.y - origin.y) / kReframeM,
                                     (l.z - origin.z) / kReframeM};
    };
    const auto east = axis({kReframeM, 0, 0}), north = axis({0, kReframeM, 0}), up = axis({0, 0, kReframeM});
    const double h = local.headingDeg * kRadPerDeg, p = local.pitchDeg * kRadPerDeg;
    const std::array<double, 3> d{std::cos(p) * std::sin(h), std::sin(p), -std::cos(p) * std::cos(h)};
    auto dot = [&](const std::array<double, 3>& a) { return a[0] * d[0] + a[1] * d[1] + a[2] * d[2]; };
    return rig::aimAt({dot(east), dot(north), dot(up)});
}

bool flightIdMatches(std::string_view flightId, const rig::Callsign& callsign) {
    const auto id = rig::Callsign::parse(flightId);
    return id && id->value() == callsign.value().substr(0, kFlightIdChars);
}

std::optional<CameraCall> PluginCore::received(const protocol::Intent& intent,
                                               const protocol::View& xplaneView, Clock::time_point now) {
    heardAt_ = now;
    intent_ = intent;
    if (intent.view) view_ = intent.view;

    if (!intent.hold) {
        if (!holding_) return std::nullopt;
        holding_ = false;
        return CameraCall::Release;
    }
    if (servedId_ == intent.acquireId) return std::nullopt;
    if (holding_) {
        // A new acquire while still holding: the release before it was never seen, as when release and
        // acquire are sent in one loop pass. The camera is already held, so it is held for this id.
        servedId_ = intent.acquireId;
        return std::nullopt;
    }
    servedId_ = intent.acquireId;
    lostId_.reset();
    if (!intent.view) view_ = xplaneView;
    holding_ = true;
    return CameraCall::Take;
}

void PluginCore::lost() {
    holding_ = false;
    lostId_ = servedId_;
}

void PluginCore::traffic(const std::vector<TcasAircraft>& aircraft, Clock::time_point now) {
    neighbours_.want(othersWanted(), nearbyWanted());
    neighbours_.at(now);
    for (const TcasAircraft& a : aircraft)
        neighbours_.listed(a.modeS, a.flightId, a.position, tcasAirframe(a.icaoType),
                           a.headingDeg.value_or(std::numeric_limits<double>::quiet_NaN()), a.aboveGroundM);
}

protocol::OthersReport PluginCore::others() const {
    // Rounded to well under a pixel or a foot, as each digit is a byte in the datagram.
    const auto rounded = [](double v, double perUnit) { return std::round(v * perUnit) / perUnit; };
    // The view is as wide as it is counted, and a sim's window is wider than it is high.
    const auto inView = [](const rig::Nudge& at) {
        return std::abs(at.rightShare) <= 0.5 && std::abs(at.upShare) <= 0.5;
    };
    std::optional<std::string> target;
    if (intent_->target)
        if (const auto callsign = rig::Callsign::parse(*intent_->target))
            target = callsign->value().substr(0, kFlightIdChars);

    protocol::OthersReport out{.aircraft = {}, .zoom = shownZoom_};
    for (const sim::Neighbour& n : neighbours_.seen(target)) {
        if (out.aircraft.size() == kMostOthers) break;
        if (!inView(n.seenAt) || (intent_->others == protocol::Others::ACTIVE && !n.active)) continue;
        out.aircraft.push_back({.aircraftType = n.airframe.type,
                                .altM = rounded(n.altM, 10),
                                .callsign = n.callsign,
                                .rangeM = std::max(rounded(n.rangeM, 1), 1.0),
                                .rightShare = rounded(n.seenAt.rightShare, 1e5),
                                .spanM = n.airframe.spanM,
                                .upShare = rounded(n.seenAt.upShare, 1e5)});
    }
    return out;
}

namespace {

std::optional<protocol::AircraftPhase> toWire(std::optional<sim::Phase> phase) {
    if (!phase) return std::nullopt;
    switch (*phase) {
        case sim::Phase::Stand:
            return protocol::AircraftPhase::STAND;
        case sim::Phase::Taxi:
            return protocol::AircraftPhase::TAXI;
        case sim::Phase::Departing:
            return protocol::AircraftPhase::DEPARTING;
        case sim::Phase::Approach:
            return protocol::AircraftPhase::APPROACH;
        case sim::Phase::Flying:
            return protocol::AircraftPhase::FLYING;
    }
    return std::nullopt;
}

}  // namespace

std::vector<protocol::NearbyAircraft> PluginCore::nearby() const {
    std::vector<protocol::NearbyAircraft> out;
    for (const sim::Nearby& n : neighbours_.around()) {
        if (out.size() == kMostNearby) break;
        out.push_back({.aircraftType = n.type,
                       .callsign = n.callsign,
                       .headingDeg = n.headingDeg ? std::optional(std::round(*n.headingDeg)) : std::nullopt,
                       .phase = toWire(n.phase),
                       .rangeM = std::round(n.rangeM)});
    }
    return out;
}

Pose PluginCore::frame(Clock::time_point now, double viewWidthPerRange) {
    const protocol::View& v = *view_;
    std::optional<rig::Callsign> target;
    if (intent_->target) target = rig::Callsign::parse(*intent_->target);
    const rig::Intent wanted{.camera = position(v),
                             .target = target,
                             .restingAim = {v.headingDeg, v.pitchDeg},
                             .zoom = v.zoom,
                             .autoZoom = intent_->autoZoom,
                             .viewWidthPerRange = viewWidthPerRange,
                             .nudge = {intent_->nudge.rightShare, intent_->nudge.upShare},
                             .cutToTarget = intent_->cutToTarget.value_or(false),
                             .panDegPerSecond = intent_->panDegPerSecond.value_or(rig::kPanDegPerSecond)};
    rig::Shot shot = rig_.step(wanted, now);
    const rig::Shot soon = rig_.soon(wanted, kNeighbourTuning.leadSeconds);
    // For the label, as for the others'.
    shot.seenAt = soon.seenAt;
    if (!trafficWanted()) neighbours_.want(false);
    neighbours_.framed(position(v), soon, viewWidthPerRange);
    shownZoom_ = shot.zoom;
    if (target)
        lastShot_ = Shot{*intent_->target, shot};
    else
        lastShot_.reset();
    return {position(v), shot.aim, shot.zoom};
}

std::optional<CameraCall> PluginCore::tick(Clock::time_point now) {
    if (!holding_ || !heardAt_ || now - *heardAt_ <= kAppSilence) return std::nullopt;
    holding_ = false;
    return CameraCall::Release;
}

std::optional<CameraCall> PluginCore::disable() {
    if (!holding_) return std::nullopt;
    holding_ = false;
    return CameraCall::Release;
}

std::optional<SniffedKey> sniffed(int virtualKey, int flags) {
    std::optional<sim::Key> key;
    switch (virtualKey) {
        case kVkLeft:
            key = sim::Key::LookLeft;
            break;
        case kVkRight:
            key = sim::Key::LookRight;
            break;
        case kVkUp:
            key = sim::Key::LookUp;
            break;
        case kVkDown:
            key = sim::Key::LookDown;
            break;
        case kVkPageUp:
            key = sim::Key::ZoomIn;
            break;
        case kVkPageDown:
            key = sim::Key::ZoomOut;
            break;
        default:
            return std::nullopt;
    }
    if ((flags & kUpFlag) != 0) return SniffedKey{*key, false};
    if ((flags & kControlFlag) == 0) return std::nullopt;
    return SniffedKey{*key, true};
}

bool PluginCore::keyDown(sim::Key key, Clock::time_point now) {
    if (!holding_) return false;
    keys_.down(key, now);
    return true;
}

protocol::XplaneState PluginCore::report(const protocol::View& xplaneView) {
    protocol::XplaneState r{};
    r.v = protocol::schema::kLinkVersion;
    r.type = protocol::XplaneStateType::XPLANE_STATE;
    r.seq = ++seq_;
    r.view = holding_ && view_ ? *view_ : xplaneView;
    r.keys = keys_.counts();
    if (intent_) r.appliedSeq = intent_->seq;
    if (othersWanted()) r.others = others();
    if (nearbyWanted()) r.nearby = nearby();

    if (holding_) {
        r.camera = protocol::CameraHold::HELD;
        r.acquireId = *servedId_;
    } else if (lostId_ && intent_ && intent_->hold && intent_->acquireId == *lostId_) {
        r.camera = protocol::CameraHold::LOST;
        r.acquireId = *lostId_;
    } else {
        r.camera = protocol::CameraHold::FREE;
        r.acquireId = intent_ ? intent_->acquireId : 0;
    }

    if (lastShot_ && intent_ && intent_->target == lastShot_->callsign) {
        if (const auto state = sim::wireState(lastShot_->shot.state))
            r.target = protocol::TargetReport{
                .aircraftType = lastShot_->shot.airframe.type,
                .altM = lastShot_->shot.altM,
                .callsign = lastShot_->callsign,
                .rangeM = lastShot_->shot.rangeM,
                .rightShare =
                    lastShot_->shot.seenAt ? std::optional(lastShot_->shot.seenAt->rightShare) : std::nullopt,
                .spanM = lastShot_->shot.airframe.spanM,
                .state = *state,
                .upShare =
                    lastShot_->shot.seenAt ? std::optional(lastShot_->shot.seenAt->upShare) : std::nullopt,
                .zoom = lastShot_->shot.zoom};
    }
    return r;
}

}  // namespace spyglass::xplane
