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

constexpr double kMetresPerNm = 1852;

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
    lastShot_.reset();
    if (!intent.view) view_ = xplaneView;
    holding_ = true;
    return CameraCall::Take;
}

void PluginCore::lost() {
    holding_ = false;
    lostId_ = servedId_;
}

void PluginCore::traffic(const std::vector<TcasAircraft>& aircraft, Clock::time_point now) {
    neighbours_.want(othersWanted(),
                     nearbyWanted() ? std::optional(*intent_->nearbyNm * kMetresPerNm) : std::nullopt);
    neighbours_.at(now);
    for (const TcasAircraft& a : aircraft)
        neighbours_.listed(a.modeS, a.flightId, a.position, tcasAirframe(a.icaoType),
                           a.headingDeg.value_or(std::numeric_limits<double>::quiet_NaN()), a.aboveGroundM);
}

std::vector<sim::Neighbour> PluginCore::othersSeen() const {
    std::optional<std::string> target;
    if (intent_->target)
        if (const auto callsign = rig::Callsign::parse(*intent_->target))
            target = callsign->value().substr(0, kFlightIdChars);
    std::vector<sim::Neighbour> seen = neighbours_.seen(target);
    if (intent_->others == protocol::Others::ACTIVE)
        std::erase_if(seen, [](const sim::Neighbour& n) { return !n.active; });
    return seen;
}

protocol::OthersReport PluginCore::others() const {
    // Rounded to well under a pixel or a foot, as each digit is a byte in the datagram.
    const auto rounded = [](double v, double perUnit) { return std::round(v * perUnit) / perUnit; };
    // The view is as wide as it is counted, and a sim's window is wider than it is high.
    const auto inView = [](const rig::Nudge& at) {
        return std::abs(at.rightShare) <= 0.5 && std::abs(at.upShare) <= 0.5;
    };
    protocol::OthersReport out{.aircraft = {}, .zoom = shownZoom_};
    for (const sim::Neighbour& n : othersSeen()) {
        if (out.aircraft.size() == kMostOthers) break;
        if (!inView(n.seenAt)) continue;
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

std::optional<protocol::XplaneNearby> PluginCore::nearbyReport(Clock::time_point now) {
    if (!nearbyWanted()) {
        nearbySentAt_.reset();
        return std::nullopt;
    }
    if (nearbySentAt_ && now - *nearbySentAt_ < kNearbyReportEvery) return std::nullopt;
    nearbySentAt_ = now;
    protocol::XplaneNearby out{.aircraft = {},
                               .type = protocol::XplaneNearbyType::XPLANE_NEARBY,
                               .v = protocol::schema::kLinkVersion};
    for (const sim::Nearby& n : neighbours_.around(kMostNearby))
        out.aircraft.push_back(
            {.aircraftType = n.type,
             .altM = std::round(n.altM),
             .bearingDeg = std::round(n.bearingDeg * 10) / 10,
             .callsign = n.callsign,
             .headingDeg = n.headingDeg ? std::optional(std::round(*n.headingDeg)) : std::nullopt,
             .phase = sim::wirePhase(n.phase),
             .rangeM = std::round(n.rangeM)});
    return out;
}

std::optional<label::Spot> spotIn(const Screen& screen, Local at, double spanM) {
    using Vector = std::array<double, 4>;
    const auto times = [](const std::array<float, 16>& m, const Vector& v) {
        Vector out{};
        for (std::size_t row = 0; row < 4; ++row)
            for (std::size_t column = 0; column < 4; ++column)
                out[row] += static_cast<double>(m[4 * column + row]) * v[column];
        return out;
    };
    const Vector clip = times(screen.projection, times(screen.world, {at.x, at.y, at.z, 1}));
    // Metres in front of the camera. Also false for a number that isn't finite.
    const double ahead = clip[3];
    if (!(ahead >= 1) || screen.picture.x <= 0) return std::nullopt;
    // From -1 to 1 across the picture, and from the bottom to the top.
    const double shape = static_cast<double>(screen.picture.y) / screen.picture.x;
    return label::Spot{.rightShare = clip[0] / ahead / 2,
                       .upShare = clip[1] / ahead / 2 * shape,
                       .spanShare = spanM * static_cast<double>(screen.projection[0]) / ahead / 2};
}

label::Flight PluginCore::flightOf(const std::string& callsign,
                                   const std::optional<std::string>& type) const {
    label::Flight flight{.callsign = callsign, .origin = {}, .destination = {}, .aircraftType = {}};
    if (type) flight.aircraftType = *type;
    const auto known = std::ranges::find(labels_->flights, callsign, &protocol::LabelFlight::callsign);
    if (known == labels_->flights.end()) return flight;
    flight.origin = known->origin;
    flight.destination = known->destination;
    // A flight plan's type wins over the sim's, which may show another model in its place.
    if (!known->aircraftType.empty()) flight.aircraftType = known->aircraftType;
    flight.radioCallsign = known->radioCallsign;
    flight.operatorCode = known->operatorCode;
    flight.wake = known->wake;
    return flight;
}

std::vector<label::Shown> PluginCore::labels(const Screen& screen, const ToLocal& toLocal,
                                             Clock::time_point now) {
    if (!labelsShown()) return {};
    const bool radar = labels_->style == protocol::LabelStyle::RADAR;
    std::optional<label::Label> card;
    std::vector<label::Tag> tags;
    std::vector<label::RadarTag> boxes;
    const auto spotOf = [&](rig::GeoPoint middle, const rig::Airframe& airframe) {
        return spotIn(screen, toLocal(middle), airframe.spanM.value_or(rig::kDefaultSpanM));
    };
    const auto trendOf = [&](const std::string& callsign, std::optional<double> altM) {
        if (altM) trends_.heard(callsign, *altM, now);
        return trends_.of(callsign);
    };

    const auto target = intent_->target ? rig::Callsign::parse(*intent_->target) : std::nullopt;
    // `seenAt` is empty until the camera has settled on the target.
    if (target && lastShot_ && lastShot_->callsign == *intent_->target && lastShot_->shot.seenAt &&
        lastShot_->shot.state == rig::TargetState::Tracking && lastShot_->shot.rangeM) {
        const rig::Shot& shot = lastShot_->shot;
        const auto middle = traffic_.position(*target);
        const auto spot = middle ? spotOf(*middle, shot.airframe) : std::nullopt;
        const label::Flight flight = flightOf(lastShot_->callsign, shot.airframe.type);
        if (spot && radar)
            boxes.push_back(label::radarTagFor(flight, *shot.rangeM, shot.altM,
                                               trendOf(lastShot_->callsign, shot.altM), *spot, true));
        else if (spot)
            card = label::Label{.card = label::cardFor(flight, *shot.rangeM, shot.altM), .spot = *spot};
    }
    if (othersWanted()) {
        for (const sim::Neighbour& n : othersSeen()) {
            const auto spot = spotOf(n.middle, n.airframe);
            if (!spot) continue;
            const label::Flight flight = flightOf(n.callsign, n.airframe.type);
            if (radar)
                boxes.push_back(
                    label::radarTagFor(flight, n.rangeM, n.altM, trendOf(n.callsign, n.altM), *spot, false));
            else
                tags.push_back(label::tagFor(flight, n.altM, *spot));
        }
    }
    return radar ? arranger_.arrange(boxes, labels_->night, screen.picture, screen.picture.x)
                 : arranger_.arrange(card, tags, labels_->night, screen.picture, screen.picture.x);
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
    gaze_ = sim::Gaze{shot.aim.headingDeg, rig::viewWidthDeg(viewWidthPerRange, shot.zoom)};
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
    r.drawsLabels = drawsLabels_;
    if (intent_) r.appliedSeq = intent_->seq;
    if (othersWanted()) r.others = others();

    if (holding_) {
        r.camera = protocol::CameraHold::HELD;
        r.acquireId = *servedId_;
        if (gaze_)
            r.gaze =
                protocol::XplaneGaze{.headingDeg = std::fmod(std::fmod(gaze_->headingDeg, 360) + 360, 360),
                                     .widthDeg = gaze_->widthDeg};
    } else if (lostId_ && intent_ && intent_->hold && intent_->acquireId == *lostId_) {
        r.camera = protocol::CameraHold::LOST;
        r.acquireId = *lostId_;
    } else {
        r.camera = protocol::CameraHold::FREE;
        r.acquireId = intent_ ? intent_->acquireId : 0;
    }

    if (holding_ && lastShot_ && intent_ && intent_->target == lastShot_->callsign) {
        if (const auto state = sim::wireState(lastShot_->shot.state))
            r.target = protocol::TargetReport{
                .aircraftType = lastShot_->shot.airframe.type,
                .altM = lastShot_->shot.altM,
                .callsign = lastShot_->callsign,
                .phase = sim::wirePhase(neighbours_.phaseOf(lastShot_->callsign.substr(0, kFlightIdChars))),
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
