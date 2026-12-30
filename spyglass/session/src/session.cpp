#include "spyglass/session/session.h"

#include <cmath>

namespace spyglass::session {

namespace {

constexpr double kMetresPerNm = 1852.0;

// Each check is written so that NaN fails it.
bool within(double value, double low, double high) { return value >= low && value <= high; }

bool validCamera(rig::GeoPoint p) {
    return within(p.latDeg, -90, 90) && within(p.lonDeg, -180, 180) && std::isfinite(p.altM);
}

bool validAim(rig::Aim a) { return a.headingDeg >= 0 && a.headingDeg < 360 && within(a.pitchDeg, -90, 90); }

std::size_t indexOf(Source source) { return static_cast<std::size_t>(source); }

}  // namespace

std::optional<View> View::make(rig::GeoPoint camera, rig::Aim aim, double zoom) {
    if (!validCamera(camera) || !validAim(aim) || !(zoom > 0 && std::isfinite(zoom))) return std::nullopt;
    return View(camera, aim, zoom);
}

Range Range::standard() { return Range(kStandardRangeNm); }

std::optional<Range> Range::nauticalMiles(double nm) {
    if (!within(nm, kShortestRangeNm, kLongestRangeNm)) return std::nullopt;
    return Range(nm);
}

double Range::metres() const { return nm_ * kMetresPerNm; }

void Session::select(Source source, std::optional<rig::Callsign> callsign) {
    auto& last = lastReport_[indexOf(source)];
    if (last && last->callsign == callsign) return;
    last = Report{callsign};

    if (!callsign) {
        selection_ = Selection{source, std::nullopt};
        return;
    }
    const bool stillDropped = selection_ && selection_->target && selection_->target->callsign == *callsign &&
                              selection_->target->outOfRange;
    if (!stillDropped) trendFrom_.reset();
    selection_ = Selection{source, Target{*callsign, stillDropped}};
}

void Session::choose(Source source, const rig::Callsign& callsign) {
    lastReport_[indexOf(source)] = Report{callsign};
    selection_ = Selection{source, Target{callsign, false}};
    trendFrom_.reset();
}

void Session::chooseNone(Source source) {
    lastReport_[indexOf(source)] = Report{std::nullopt};
    selection_ = Selection{source, std::nullopt};
}

void Session::sourceGone(Source source) {
    lastReport_[indexOf(source)].reset();
    if (selection_ && selection_->source == source) selection_.reset();
}

void Session::targetRange(const rig::Callsign& callsign, double rangeM, ownership::Clock::time_point now) {
    if (!selection_ || !selection_->target || selection_->target->callsign != callsign) return;
    Target& target = *selection_->target;
    if (!std::isfinite(rangeM)) {
        target.outOfRange = true;
        return;
    }
    if (trendFrom_ && now - trendFrom_->at < kRangeTrendWindow) return;
    const bool movingAway = trendFrom_ && rangeM - trendFrom_->metres > kMovingAwayM;
    trendFrom_ = RangeReading{rangeM, now};
    if (movingAway && rangeM > range_.metres()) target.outOfRange = true;
}

bool Session::setRange(Range range) {
    const bool longer = range.nm() > range_.nm();
    range_ = range;
    if (!longer || !selection_ || !selection_->target || !selection_->target->outOfRange) return false;
    selection_->target->outOfRange = false;
    trendFrom_.reset();
    return true;
}

std::optional<rig::Callsign> Session::followed() const {
    if (selection_ && selection_->target && !selection_->target->outOfRange)
        return selection_->target->callsign;
    return std::nullopt;
}

std::optional<rig::Intent> Session::intent() const {
    if (!home_) return std::nullopt;
    return rig::Intent{home_->camera(), followed(), home_->aim(), home_->zoom()};
}

}  // namespace spyglass::session
