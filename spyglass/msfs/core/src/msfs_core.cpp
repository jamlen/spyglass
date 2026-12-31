#include "spyglass/msfs/msfs_core.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>

#include "spyglass/rig/wingspans.h"

namespace spyglass::msfs {

namespace own = session::ownership;

namespace {

rig::GeoPoint position(const protocol::View& v) { return {v.latDeg, v.lonDeg, v.altM}; }

std::string lettersAndDigits(std::string_view s) {
    std::string out;
    for (const char c : s) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u)) out.push_back(static_cast<char>(std::toupper(u)));
    }
    return out;
}

std::optional<CameraCall> callFor(std::optional<own::CameraAction> action) {
    if (!action) return std::nullopt;
    return *action == own::CameraAction::Acquire ? CameraCall::Acquire : CameraCall::Release;
}

}  // namespace

double fovFor(double zoom) { return std::clamp(kNormalFovRad / zoom, kMinFovRad, kMaxFovRad); }

double zoomFor(double fovRad) { return kNormalFovRad / fovRad; }

double viewWidthPerRangeAt(double zoom) {
    constexpr double kWidthPerHeight = rig::kViewWidthPerRange / kNormalFovRad;
    return kWidthPerHeight * 2 * std::tan(fovFor(zoom) / 2) * zoom;
}

protocol::View readbackView(rig::GeoPoint camera, double pbhPitch, double pbhBank, double fovRad) {
    return sim::wireView(camera, pbhBank, -pbhPitch, zoomFor(fovRad));
}

bool atcIdMatches(std::string_view atcId, const rig::Callsign& callsign) {
    return lettersAndDigits(atcId) == lettersAndDigits(callsign.value());
}

std::optional<std::string> icaoTypeOf(std::string_view atcModel) {
    constexpr std::string_view kKey = "AC_MODEL";
    if (const auto at = atcModel.find(kKey); at != std::string_view::npos) {
        atcModel.remove_prefix(at + kKey.size());
        atcModel = atcModel.substr(0, atcModel.find('.'));
    }
    return rig::icaoTypeDesignator(atcModel);
}

rig::Airframe airframeFor(double wingspanM, std::string_view atcModel) {
    rig::Airframe airframe{icaoTypeOf(atcModel), std::nullopt};
    // NaN fails both comparisons.
    if (wingspanM >= kMinSpanM && wingspanM <= kMaxSpanM)
        airframe.spanM = wingspanM;
    else if (airframe.type)
        airframe.spanM = rig::wingspanOfType(*airframe.type);
    return airframe;
}

void Traffic::want(std::optional<rig::Callsign> callsign) {
    if (callsign == wanted_) return;
    wanted_ = std::move(callsign);
    found_.reset();
    scannedAt_.reset();
}

bool Traffic::listed(std::uint32_t objectId, std::string_view atcId, rig::GeoPoint position, double wingspanM,
                     std::string_view atcModel, double headingDeg) {
    if (!wanted_ || !atcIdMatches(atcId, *wanted_)) return false;
    found_ = Found{objectId, position, headingDeg, now_, airframeFor(wingspanM, atcModel)};
    return true;
}

void Traffic::moved(std::uint32_t objectId, rig::GeoPoint position, double headingDeg) {
    if (!found_ || found_->objectId != objectId) return;
    found_->position = position;
    found_->headingDeg = headingDeg;
    found_->at = now_;
}

void Traffic::forget() {
    found_.reset();
    scannedAt_.reset();
}

std::optional<std::uint32_t> Traffic::followed() const {
    if (!found_) return std::nullopt;
    return found_->objectId;
}

bool Traffic::scanDue() {
    if (!wanted_ || fresh()) return false;
    if (scannedAt_ && now_ - *scannedAt_ < kScanEvery) return false;
    scannedAt_ = now_;
    return true;
}

rig::Airframe Traffic::airframe(const rig::Callsign& callsign) {
    if (callsign != wanted_ || !found_) return {};
    return found_->airframe;
}

std::optional<rig::GeoPoint> Traffic::position(const rig::Callsign& callsign) {
    if (callsign != wanted_ || !fresh()) return std::nullopt;
    return rig::aimOn(found_->position, found_->headingDeg, found_->airframe.spanM, 0);
}

std::optional<std::chrono::sys_seconds> simTime(double secondsOfDay, double day, double month, double year) {
    using namespace std::chrono;
    // Also false for a number that isn't finite.
    const auto within = [](double v, double least, double most) { return v >= least && v <= most; };
    if (!within(secondsOfDay, 0, 86400) || !within(day, 1, 31) || !within(month, 1, 12) ||
        !within(year, 1900, 2200))
        return std::nullopt;
    const year_month_day date{std::chrono::year{static_cast<int>(year)},
                              std::chrono::month{static_cast<unsigned>(month)},
                              std::chrono::day{static_cast<unsigned>(day)}};
    if (!date.ok()) return std::nullopt;
    return sys_days{date} + seconds{static_cast<int>(secondsOfDay)};
}

std::optional<CameraCall> Core::received(const protocol::Intent& intent) {
    intent_ = intent;
    traffic_.want(intent.target ? rig::Callsign::parse(*intent.target) : std::nullopt);
    if (intent.view) view_ = intent.view;
    if (!intent.hold) return apply(own::ReleaseRequested{});
    if (servedId_ == intent.acquireId) return std::nullopt;
    if (!intent.view) {
        // ADR 0007 rule 4: without a view, the camera holds MSFS's, which must be read first.
        if (!simView_) return std::nullopt;
        view_ = simView_;
    }
    servedId_ = intent.acquireId;
    lastRejection_.reset();
    return apply(own::AcquireRequested{});
}

std::optional<CameraCall> Core::status(own::CameraAvailability availability) {
    return apply(own::StatusReceived{availability});
}

void Core::rejected(Clock::time_point at) {
    lastRejection_ = at;
    apply(own::CameraRejected{at});
}

void Core::tick(Clock::time_point now) {
    traffic_.at(now);
    neighbours_.at(now);
    apply(own::Tick{now});
}

std::optional<Pose> Core::frame(Clock::time_point now) {
    const own::PoseRate rate = own::poseRate(state_);
    if (rate == own::PoseRate::None || !view_) return std::nullopt;
    if (rate == own::PoseRate::Probe) {
        if (lastProbe_ && now - *lastProbe_ < own::kProbeInterval) return std::nullopt;
        lastProbe_ = now;
    }
    std::optional<rig::Callsign> target;
    if (intent_ && intent_->target) target = rig::Callsign::parse(*intent_->target);
    const std::optional<double> autoZoom = intent_ ? intent_->autoZoom : std::nullopt;
    const rig::Nudge nudge =
        intent_ ? rig::Nudge{intent_->nudge.rightShare, intent_->nudge.upShare} : rig::Nudge{};
    const double panDegPerSecond =
        (intent_ ? intent_->panDegPerSecond : std::nullopt).value_or(rig::kPanDegPerSecond);
    const rig::Intent wanted{.camera = position(*view_),
                             .target = target,
                             .restingAim = {view_->headingDeg, view_->pitchDeg},
                             .zoom = view_->zoom,
                             .autoZoom = autoZoom,
                             .nudge = nudge,
                             .cutToTarget = intent_ && intent_->cutToTarget.value_or(false),
                             .panDegPerSecond = panDegPerSecond};
    const rig::Shot shot = rig_.step(wanted, now);
    const rig::Shot soon = rig_.soon(wanted, kNeighbourTuning.leadSeconds);
    const double viewWidth = viewWidthPerRangeAt(soon.zoom);
    neighbours_.reach(shot.rangeM);
    neighbours_.framed(position(*view_), soon, viewWidth);
    // The rig frames for `rig::kViewWidthPerRange`; the label needs where MSFS shows the aircraft.
    std::optional<rig::Nudge> seenAt = soon.seenAt;
    if (seenAt) {
        seenAt->rightShare *= rig::kViewWidthPerRange / viewWidth;
        seenAt->upShare *= rig::kViewWidthPerRange / viewWidth;
    }
    lastTarget_.reset();
    if (const auto state = sim::wireState(shot.state); state && target)
        lastTarget_ =
            protocol::TargetReport{.aircraftType = shot.airframe.type,
                                   .altM = shot.altM,
                                   .callsign = target->value(),
                                   .phase = sim::wirePhase(neighbours_.phaseOf(target->value())),
                                   .rangeM = shot.rangeM,
                                   .rightShare = seenAt ? std::optional(seenAt->rightShare) : std::nullopt,
                                   .spanM = shot.airframe.spanM,
                                   .state = *state,
                                   .upShare = seenAt ? std::optional(seenAt->upShare) : std::nullopt,
                                   .zoom = shot.zoom};
    gaze_ = sim::Gaze{shot.aim.headingDeg, rig::viewWidthDeg(viewWidthPerRangeAt(shot.zoom), shot.zoom)};
    return Pose{position(*view_), shot.aim, shot.zoom};
}

void Core::keyDown(sim::Key key, Clock::time_point now) {
    if (std::holds_alternative<own::Tracking>(state_) || std::holds_alternative<own::Interrupted>(state_))
        keys_.down(key, now);
}

sim::Report Core::report() const {
    sim::Report r;
    r.acquireId = servedId_ ? *servedId_ : intent_ ? intent_->acquireId : 0;
    if (intent_) r.appliedSeq = intent_->seq;
    r.view = simView_;
    r.lastRejection = lastRejection_;
    r.keys = keys_.counts();
    if (std::holds_alternative<own::Tracking>(state_) || std::holds_alternative<own::Interrupted>(state_)) {
        r.camera = sim::Camera::Acquired;
        if (view_) r.view = view_;
        r.gaze = gaze_;
    } else if (const auto* lost = std::get_if<own::Lost>(&state_);
               lost && lost->reason == own::LossReason::AcquiredByOther)
        r.camera = sim::Camera::AcquiredByOther;
    else if (lost && lost->reason == own::LossReason::UserDisabled)
        r.camera = sim::Camera::UserDisabled;
    if (intent_ && intent_->target && lastTarget_ && lastTarget_->callsign == *intent_->target)
        r.target = lastTarget_;
    r.time = time_;
    if (r.camera == sim::Camera::Acquired) {
        r.neighbours = neighbours_.seen(intent_ ? intent_->target : std::nullopt);
        r.nearby = neighbours_.around(kMostNearby);
    }
    return r;
}

std::optional<CameraCall> Core::connected() {
    state_ = own::Idle{};
    servedId_.reset();
    simView_.reset();
    lastRejection_.reset();
    lastTarget_.reset();
    gaze_.reset();
    traffic_.forget();
    neighbours_.forget();
    time_.reset();
    if (!intent_) return std::nullopt;
    return received(*intent_);
}

std::optional<CameraCall> Core::disable() { return apply(own::ReleaseRequested{}); }

std::optional<CameraCall> Core::apply(const own::Event& event) {
    const own::Transition t = own::next(state_, event);
    if (!(t.state == state_)) lastProbe_.reset();
    state_ = t.state;
    return callFor(t.action);
}

}  // namespace spyglass::msfs
