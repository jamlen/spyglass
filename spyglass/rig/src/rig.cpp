#include "spyglass/rig/rig.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <optional>

namespace spyglass::rig {

namespace {

bool isFinite(GeoPoint p) {
    return std::isfinite(p.latDeg) && std::isfinite(p.lonDeg) && std::isfinite(p.altM);
}

double autoZoomFor(double share, double viewWidthPerRange, double rangeM, double spanM) {
    return std::clamp(share * viewWidthPerRange * rangeM / spanM, 1.0, kMaxAutoZoom);
}

// The aim that shows the target `nudge` of the view's width away from the centre, at `zoom`: to move it
// right on screen, the camera turns left. The angle doesn't depend on the target's distance, so the
// target keeps its place on screen as it comes closer.
Aim nudged(Aim aim, Nudge nudge, double viewWidthPerRange, double zoom) {
    constexpr double kDegPerRad = 180 / std::numbers::pi;
    const double right = std::atan(nudge.rightShare * viewWidthPerRange / zoom) * kDegPerRad;
    const double up = std::atan(nudge.upShare * viewWidthPerRange / zoom) * kDegPerRad;
    return {std::fmod(aim.headingDeg - right + 360.0, 360.0), std::clamp(aim.pitchDeg - up, -90.0, 90.0)};
}

bool sameCamera(GeoPoint a, GeoPoint b) {
    return a.latDeg == b.latDeg && a.lonDeg == b.lonDeg && a.altM == b.altM;
}

// A pair of values moving together: the aim's heading and pitch, or the zoom's logarithm and nothing.
struct Rate {
    double a;
    double b;
};

// One frame of a move across `gap` (the goal less where it is now), as an operator makes it: its speed,
// `rate`, changes by at most `accel` a second, up to `top`, and falls in time to stop on the goal.
// Returns the step to take, or nothing when the step reaches the goal: it stops there rather than
// swing past.
std::optional<Rate> glide(Rate& rate, Rate gap, double top, double accel, double seconds) {
    const double distance = std::hypot(gap.a, gap.b);
    const double speed = std::min(top, std::sqrt(2 * accel * distance));
    const Rate want = distance > 0 ? Rate{gap.a / distance * speed, gap.b / distance * speed} : Rate{0, 0};
    const Rate change{want.a - rate.a, want.b - rate.b};
    const double size = std::hypot(change.a, change.b);
    const double most = accel * seconds;
    const double scale = size > most ? most / size : 1;
    rate = {rate.a + change.a * scale, rate.b + change.b * scale};
    const Rate step{rate.a * seconds, rate.b * seconds};
    if (std::hypot(step.a, step.b) >= distance) return std::nullopt;
    return step;
}

// The most zoom that still shows something `degrees` off the middle of the view, `kFindInViewShare` of
// the way to its edge. 0 when no zoom can.
double zoomToSee(double degrees, double viewWidthPerRange) {
    constexpr double kRadPerDeg = std::numbers::pi / 180;
    const double halfViewDeg = degrees / kFindInViewShare;
    if (halfViewDeg >= 89) return 0;
    return viewWidthPerRange / (2 * std::tan(halfViewDeg * kRadPerDeg));
}

// The turn from one aim to another, the short way round in heading.
struct Turn {
    double headingDeg;
    double pitchDeg;
    double degrees;
};

Turn turnBetween(Aim from, Aim to) {
    const double h = std::remainder(to.headingDeg - from.headingDeg, 360.0);
    const double p = to.pitchDeg - from.pitchDeg;
    return {h, p, std::hypot(h, p)};
}

// A point `aim` looks straight at.
Enu ahead(Aim aim) {
    constexpr double kRadPerDeg = std::numbers::pi / 180;
    const double h = aim.headingDeg * kRadPerDeg, p = aim.pitchDeg * kRadPerDeg;
    return {std::sin(h) * std::cos(p), std::cos(h) * std::cos(p), std::sin(p)};
}

}  // namespace

double viewWidthDeg(double viewWidthPerRange, double zoom) {
    return 2 * std::atan(viewWidthPerRange / (2 * zoom)) * 180 / std::numbers::pi;
}

std::optional<Nudge> placeInView(Enu target, Aim aim, double viewWidthPerRange, double zoom) {
    constexpr double kRadPerDeg = std::numbers::pi / 180;
    const double h = aim.headingDeg * kRadPerDeg, p = aim.pitchDeg * kRadPerDeg;
    const double along = target.eastM * std::sin(h) + target.northM * std::cos(h);
    const double right = target.eastM * std::cos(h) - target.northM * std::sin(h);
    const double ahead = along * std::cos(p) + target.upM * std::sin(p);
    const double up = target.upM * std::cos(p) - along * std::sin(p);
    if (!(ahead > 0)) return std::nullopt;
    const double perShare = zoom / (viewWidthPerRange * ahead);
    const Nudge place{right * perShare, up * perShare};
    if (!std::isfinite(place.rightShare) || !std::isfinite(place.upShare)) return std::nullopt;
    return place;
}

GeoPoint aimOn(GeoPoint position, std::optional<double> headingDeg, std::optional<double> spanM,
               double upShare) {
    const double span = spanM.value_or(kDefaultSpanM);
    const bool known = headingDeg && std::isfinite(*headingDeg);
    return shifted(position, known ? *headingDeg : 0, known ? kAimForwardSpan * span : 0, upShare * span);
}

Rig::Speeds Rig::speedsFor(const Intent& intent, std::optional<double> rangeM) const {
    const double set = std::clamp(intent.panDegPerSecond, kSlowestPanDegPerSecond, kFastestPanDegPerSecond) /
                       kPanDegPerSecond;
    if (set >= 1) return {set, set};
    if (settled_) return {1, 1};
    // A slow pan would never catch an aircraft that crosses the view as fast.
    double crossing = 0;
    if (rangeM && *rangeM > 0 && lastSeen_) {
        const Enu& v = lastSeen_->velocity;
        constexpr double kDegPerRad = 180 / std::numbers::pi;
        crossing = std::hypot(v.eastM, v.northM, v.upM) / *rangeM * kDegPerRad / kPanDegPerSecond;
    }
    return {std::min(set + crossing, 1.0), 1};
}

double Rig::eased(double wanted, Speeds speeds, Clock::time_point now) {
    if (!lastZoom_ || now - lastZoom_->at > kZoomEaseGap) {
        lastZoom_ = LastZoom{wanted, 0, now};
        return wanted;
    }
    // The zoom moves in its logarithm, so doubling it takes as long at any zoom.
    const double seconds = std::chrono::duration<double>(now - lastZoom_->at).count();
    const double usual = std::log(kZoomRatePerSecond);
    Rate rate{lastZoom_->rate, 0};
    const auto step = glide(rate, {std::log(wanted / lastZoom_->zoom), 0}, speeds.top * usual,
                            speeds.accelScale * usual / kSpeedUpSeconds, seconds);
    const double zoom = step ? lastZoom_->zoom * std::exp(step->a) : wanted;
    lastZoom_ = LastZoom{zoom, rate.a, now};
    return zoom;
}

Shot Rig::step(const Intent& intent, Clock::time_point now) {
    Shot shot = wanted(intent, now);
    const bool restart =
        !motion_ || now - motion_->at > kZoomEaseGap || !sameCamera(motion_->camera, intent.camera);
    // Until the sim finds a new target the camera holds where it is: heading for the resting aim meanwhile
    // made a detour (MSFS takes a moment to find one).
    const bool unfound = intent.target && !shot.rangeM;
    if (restart) {
        lastZoom_.reset();
        finding_ = Finding::No;
        // Taken before the sim has the target, the camera cuts to it later.
        findPending_ = intent.cutToTarget && unfound;
        findPendingSince_ = now;
    } else if (intent.target != lastTarget_) {
        finding_ = Finding::No;
        findPending_ = intent.target.has_value();
        findPendingSince_ = now;
    }
    if (intent.target != lastTarget_) {
        settled_ = false;
        lastOff_.reset();
        targetSince_ = now;
    }
    lastTarget_ = intent.target;

    if (restart || !unfound) {
        hold_.reset();
    } else {
        // Where it stops is set when the hold starts: worked out afresh each frame, it would stay a
        // braking distance ahead and the camera would never slow.
        if (!hold_) {
            const double accelScale = speedsFor(intent, std::nullopt).accelScale;
            hold_ = Hold{stoppingAim(accelScale), stoppingZoom(accelScale)};
        }
        shot.aim = hold_->aim;
        shot.zoom = hold_->zoom;
    }
    if (findPending_ && !unfound) {
        findPending_ = false;
        settled_ = false;  // it may have come to rest while the sim looked for the target
        targetSince_ = now;
        finding_ = Finding::PullingBack;
        findZoom_ =
            std::max(std::min(kFindZoom, intent.zoom),
                     zoomToSee(turnBetween(motion_->aim, shot.aim).degrees, intent.viewWidthPerRange));
    }

    // Until it has settled, so that turning `cutToTarget` on ends a swing already under way.
    const bool cutsToTarget = intent.cutToTarget && !restart && !unfound && !settled_;
    if (cutsToTarget) {
        lastZoom_.reset();
        finding_ = Finding::No;
    }

    const Aim want = shot.aim;
    const Speeds speeds = speedsFor(intent, shot.rangeM);
    const double seconds = restart ? 0 : std::chrono::duration<double>(now - motion_->at).count();
    if (seconds > 0) frameSeconds_ = std::clamp(seconds, kLeastFrameSeconds, kMostFrameSeconds);
    if (restart || cutsToTarget) {
        motion_ = Motion{want, 0, 0, now, intent.camera};
    } else {
        const double top = finding_ == Finding::PullingBack ? kDriftDegPerSecond : kPanDegPerSecond;
        shot.aim = glided(want, speeds.top * top, speeds.accelScale * kPanAccelDegPerSecond2, seconds);
    }
    motion_->at = now;

    const double framedZoom = shot.zoom;
    const double zoomGoal = finding_ == Finding::No ? framedZoom : std::min(framedZoom, findZoom_);
    shot.zoom = eased(zoomGoal, speeds, now);
    if (finding_ == Finding::PullingBack && shot.zoom == zoomGoal) finding_ = Finding::Swinging;
    if (finding_ == Finding::Swinging && turnBetween(shot.aim, want).degrees < kPushInDeg)
        finding_ = Finding::No;
    const auto off = placeInView(ahead(want), shot.aim, intent.viewWidthPerRange, shot.zoom);
    settled_ = settled_ || restart || settling(intent, off, framedZoom, seconds, now);
    lastOff_ = off;
    shot.settled = settled_;
    if (lastSeen_) {
        if (settled_)
            shot.seenAt = placeInView(toEnu(intent.camera, lastSeen_->position), shot.aim,
                                      intent.viewWidthPerRange, shot.zoom);
        shot.altM = lastSeen_->position.altM;
    }
    return shot;
}

Shot Rig::soon(const Intent& intent, double seconds) const {
    // The target alone, flying on from where it was last seen.
    struct FlyingOn : Traffic {
        std::optional<LastSeen> from;
        double seconds = 0;
        std::optional<GeoPoint> position(const Callsign&) override {
            if (!from) return std::nullopt;
            return movedOn(from->position, from->velocity, seconds);
        }
        Airframe airframe(const Callsign&) override { return from ? from->airframe : Airframe{}; }
    } traffic;
    if (lastSeen_ && lastSeen_->target == intent.target) traffic.from = lastSeen_;

    // In steps as long as the sim's last frame: how the camera stops depends on them a little.
    const int steps = std::max(1, static_cast<int>(std::lround(seconds / frameSeconds_)));
    const Clock::time_point start = motion_ ? motion_->at : Clock::time_point{};
    Rig ahead = *this;
    ahead.traffic_ = &traffic;
    Shot shot{};
    for (int i = 1; i <= steps; ++i) {
        traffic.seconds = seconds * i / steps;
        shot = ahead.step(intent, start + std::chrono::duration_cast<Clock::duration>(
                                              std::chrono::duration<double>(traffic.seconds)));
    }
    shot.settled = settled_;
    if (!settled_) shot.seenAt.reset();
    return shot;
}

// Whether the camera has all but stopped on the aim it wants, now `off` the middle of the view, with the
// find over and the zoom at its goal: just before the push-in, the camera is all but still too.
bool Rig::settling(const Intent& intent, std::optional<Nudge> off, double framedZoom, double seconds,
                   Clock::time_point now) const {
    if (intent.cutToTarget && now - targetSince_ < kCutWait) return false;
    if (findPending_ && now - findPendingSince_ < kFindWait) return false;
    if (finding_ != Finding::No || !off || !lastOff_ || !(seconds > 0)) return false;
    const double moved = std::hypot(off->rightShare - lastOff_->rightShare, off->upShare - lastOff_->upShare);
    return std::hypot(off->rightShare, off->upShare) < kSettledShare &&
           moved / seconds < kSettledSharePerSecond && std::abs(lastZoom_->rate) < kSettledZoomRate &&
           std::abs(std::log(framedZoom / lastZoom_->zoom)) < kSettledZoomOff;
}

// Where the camera comes to rest if it brakes now, at the pan's acceleration.
Aim Rig::stoppingAim(double accelScale) const {
    const Motion& m = *motion_;
    const double speed = std::hypot(m.headingRate, m.pitchRate);
    const double brakeSeconds = speed / (accelScale * kPanAccelDegPerSecond2) / 2;
    return {std::fmod(m.aim.headingDeg + m.headingRate * brakeSeconds + 360.0, 360.0),
            std::clamp(m.aim.pitchDeg + m.pitchRate * brakeSeconds, -90.0, 90.0)};
}

// The zoom the camera comes to rest at if it brakes now.
double Rig::stoppingZoom(double accelScale) const {
    const double accel = accelScale * std::log(kZoomRatePerSecond) / kSpeedUpSeconds;
    const double rate = lastZoom_->rate;
    return lastZoom_->zoom * std::exp(rate * std::abs(rate) / accel / 2);
}

Aim Rig::glided(Aim want, double topDegPerSecond, double accelDegPerSecond2, double seconds) {
    Motion& m = *motion_;
    const Turn turn = turnBetween(m.aim, want);
    Rate rate{m.headingRate, m.pitchRate};
    const auto step =
        glide(rate, {turn.headingDeg, turn.pitchDeg}, topDegPerSecond, accelDegPerSecond2, seconds);
    m.headingRate = rate.a;
    m.pitchRate = rate.b;
    m.aim = step ? Aim{std::fmod(m.aim.headingDeg + step->a + 360.0, 360.0),
                       std::clamp(m.aim.pitchDeg + step->b, -90.0, 90.0)}
                 : want;
    return m.aim;
}

Shot Rig::wanted(const Intent& intent, Clock::time_point now) {
    if (!intent.target) {
        lastSeen_.reset();
        return {intent.restingAim, intent.zoom, TargetState::None, std::nullopt, {}};
    }
    if (lastSeen_ && lastSeen_->target != *intent.target) lastSeen_.reset();

    const auto where = traffic_->position(*intent.target);
    const bool valid = where && isFinite(*where);
    if (valid) {
        const double seconds = motion_ ? std::chrono::duration<double>(now - motion_->at).count() : 0;
        const Enu velocity =
            lastSeen_ ? velocityAfter(lastSeen_->velocity, lastSeen_->position, *where, seconds) : Enu{};
        lastSeen_ = LastSeen{*intent.target, *where, traffic_->airframe(*intent.target), velocity};
    } else if (lastSeen_) {
        lastSeen_->velocity = {};
    }

    const TargetState state = valid   ? TargetState::Tracking
                              : where ? TargetState::BadPosition
                                      : TargetState::NotFound;
    if (!lastSeen_) return {intent.restingAim, intent.zoom, state, std::nullopt, {}};

    const Enu offset = toEnu(intent.camera, lastSeen_->position);
    const double rangeM = std::hypot(offset.eastM, offset.northM, offset.upM);
    const double span = lastSeen_->airframe.spanM.value_or(kDefaultSpanM);
    const double zoom =
        intent.autoZoom ? autoZoomFor(*intent.autoZoom, intent.viewWidthPerRange, rangeM, span) : intent.zoom;
    return {nudged(aimAt(offset), intent.nudge, intent.viewWidthPerRange, zoom), zoom, state, rangeM,
            lastSeen_->airframe};
}

}  // namespace spyglass::rig
