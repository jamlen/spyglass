#include "spyglass/sim/neighbours.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>
#include <tuple>
#include <utility>

namespace spyglass::sim {

namespace {

double metresBetween(rig::GeoPoint a, rig::GeoPoint b) {
    const rig::Enu d = rig::toEnu(a, b);
    return std::hypot(d.eastM, d.northM, d.upM);
}

}  // namespace

void Neighbours::want(bool seen, std::optional<double> aroundM) {
    const bool was = wanted();
    wantSeen_ = seen;
    aroundM_ = aroundM;
    if (wanted() != was) forget();
}

void Neighbours::forget() {
    aircraft_.clear();
    scannedAt_.reset();
    framedAt_.reset();
    camera_.reset();
    user_.reset();
    targetM_.reset();
}

void Neighbours::at(Clock::time_point now) {
    now_ = now;
    std::erase_if(aircraft_, [&](const auto& a) { return now - a.second.at > tuning_.stale; });
}

bool Neighbours::scanDue() {
    if (!wanted() || !camera_ || !user_ || (scannedAt_ && now_ - *scannedAt_ < kListEvery)) return false;
    scannedAt_ = now_;
    return true;
}

std::uint32_t Neighbours::scanRadiusM() const {
    const double farthest =
        std::max({kNearFlyingM, aroundM_.value_or(0), aroundM_ ? targetM_.value_or(0) : 0});
    const double needed = kNearMargin * farthest + (camera_ && user_ ? metresBetween(*camera_, *user_) : 0);
    // Also false for a number that isn't finite.
    return static_cast<std::uint32_t>(needed < kMostScanRadiusM ? needed : kMostScanRadiusM);
}

void Neighbours::listed(std::uint32_t objectId, std::string_view name, rig::GeoPoint position,
                        rig::Airframe airframe, double headingDeg, std::optional<double> aboveGroundM) {
    const auto callsign = rig::Callsign::parse(name);
    if (!wanted() || !callsign) return;
    Aircraft& a = aircraft_[objectId];
    if (a.callsign != callsign->value()) a = Aircraft{};
    a.callsign = callsign->value();
    a.airframe = std::move(airframe);
    a.aboveGroundM = aboveGroundM;
    put(a, position, headingDeg);
    if (camera_) a.rangeM = metresBetween(*camera_, position);
}

void Neighbours::moved(std::uint32_t objectId, rig::GeoPoint position, double headingDeg) {
    const auto i = aircraft_.find(objectId);
    if (i == aircraft_.end()) return;
    put(i->second, position, headingDeg);
}

void Neighbours::put(Aircraft& a, rig::GeoPoint position, double headingDeg) {
    a.position = position;
    a.headingDeg = headingDeg;
    a.at = now_;
    if (!a.movedFrom) {
        a.movedFrom = position;
    } else if (metresBetween(*a.movedFrom, position) >= kActiveM) {
        a.movedFrom = position;
        a.movedAt = now_;
    }
    // Long enough for uneven positions not to matter; a listing alone comes every `kListEvery`.
    constexpr double kTimedSeconds = 1;
    const double seconds = std::chrono::duration<double>(now_ - a.timedAt).count();
    if (!a.timedFrom || seconds >= kTimedSeconds) {
        if (a.timedFrom) {
            const double mps = metresBetween(*a.timedFrom, position) / seconds;
            a.flying = mps >= (a.flying ? kLandedMps : kFlyingMps);
            a.fast = mps >= (a.fast ? kTaxiMps : kDepartingMps);
        }
        a.timedFrom = position;
        a.timedAt = now_;
    }
    if (!a.climbFromM || now_ - a.climbAt >= kClimbTimed) {
        if (a.climbFromM) {
            const double climb =
                (position.altM - *a.climbFromM) / std::chrono::duration<double>(now_ - a.climbAt).count();
            if (climb <= -kClimbMps)
                a.approaching = a.aboveGroundM && *a.aboveGroundM < kApproachM;
            else if (climb >= kClimbMps)
                a.approaching = false;
        }
        a.climbFromM = position.altM;
        a.climbAt = now_;
    }
    if (!a.aboveGroundM) return;
    if (*a.aboveGroundM >= kOnGroundM) {
        a.landing = true;
    } else {
        a.approaching = false;
        if (!a.fast) a.landing = false;
    }
}

std::optional<Phase> Neighbours::phase(const Aircraft& a) const {
    // The sim may not know the ground far from the camera, but nothing taxies this fast.
    if (!a.aboveGroundM) return a.flying ? std::optional(Phase::Flying) : std::nullopt;
    if (*a.aboveGroundM < kOnGroundM) {
        if (a.fast) return a.landing ? Phase::Approach : Phase::Departing;
        return active(a) ? Phase::Taxi : Phase::Stand;
    }
    return a.approaching ? Phase::Approach : Phase::Flying;
}

std::optional<Phase> Neighbours::phaseOf(std::string_view callsign) const {
    const Aircraft* nearest = nullptr;
    for (const auto& [id, a] : aircraft_)
        if (a.callsign == callsign && (!nearest || a.rangeM < nearest->rangeM)) nearest = &a;
    return nearest ? phase(*nearest) : std::nullopt;
}

bool Neighbours::own(const Aircraft& a) const {
    return user_ && metresBetween(*user_, a.position) < kOwnWithinM;
}

bool Neighbours::active(const Aircraft& a) const { return a.movedAt && now_ - *a.movedAt < kActiveFor; }

std::vector<std::uint32_t> Neighbours::followed() const {
    if (!wantSeen_) return {};
    // A little beyond the picture's edges, whatever its shape.
    const auto inPicture = [](const Aircraft& a) {
        return a.seenAt && std::abs(a.seenAt->rightShare) < 0.75 && std::abs(a.seenAt->upShare) < 0.75;
    };
    std::vector<std::tuple<bool, bool, double, std::uint32_t>> near;
    for (const auto& [id, a] : aircraft_)
        if (a.rangeM <= kNearMargin * nearM(a)) near.emplace_back(!inPicture(a), !a.flying, a.rangeM, id);
    std::ranges::sort(near);
    if (near.size() > kMostNear) near.resize(kMostNear);
    std::vector<std::uint32_t> ids;
    for (const auto& [outside, landed, range, id] : near) ids.push_back(id);
    return ids;
}

void Neighbours::framed(rig::GeoPoint camera, const rig::Shot& soon, double viewWidthPerRange) {
    if (!wanted()) return;
    const double seconds = framedAt_ ? std::chrono::duration<double>(now_ - *framedAt_).count() : 0;
    // More than one frame at a time: the first one's time stands for them all.
    if (framedAt_ && seconds == 0) return;
    for (auto& [id, a] : aircraft_) {
        const rig::GeoPoint middle =
            rig::aimOn(a.position, a.headingDeg, a.airframe.spanM, tuning_.aimAboveSpan);
        a.rangeM = metresBetween(camera, middle);
        a.velocity = a.middle ? rig::velocityAfter(a.velocity, *a.middle, middle, seconds) : rig::Enu{};
        a.middle = middle;
        a.seenAt = rig::placeInView(rig::toEnu(camera, rig::movedOn(middle, a.velocity, tuning_.leadSeconds)),
                                    soon.aim, viewWidthPerRange, soon.zoom);
    }
    camera_ = camera;
    framedAt_ = now_;
    zoom_ = soon.zoom;
    settled_ = soon.settled;
}

std::vector<Neighbour> Neighbours::seen(const std::optional<std::string>& target) const {
    std::vector<Neighbour> near;
    if (!wantSeen_ || !settled_) return near;
    for (const auto& [id, a] : aircraft_) {
        if (own(a)) continue;
        if (a.seenAt && a.rangeM > 0 && a.rangeM <= nearM(a) && a.callsign != target)
            near.push_back({.callsign = a.callsign,
                            .airframe = a.airframe,
                            .altM = a.position.altM,
                            .middle = a.middle.value_or(a.position),
                            .flying = a.flying,
                            .active = active(a),
                            .rangeM = a.rangeM,
                            .seenAt = *a.seenAt,
                            .zoom = zoom_});
    }
    std::ranges::sort(near, {}, &Neighbour::rangeM);
    // Labels are told apart by callsign: of two aircraft with the same one, the nearer has it.
    std::set<std::string> named;
    std::erase_if(near, [&](const Neighbour& n) { return !named.insert(n.callsign).second; });
    std::ranges::stable_partition(near, &Neighbour::flying);
    return near;
}

std::vector<Nearby> Neighbours::around(std::size_t most) const {
    std::vector<std::pair<double, const Aircraft*>> near;
    if (!aroundM_ || !camera_) return {};
    for (const auto& [id, a] : aircraft_)
        if (!own(a) && a.rangeM <= *aroundM_) near.emplace_back(a.rangeM, &a);
    std::ranges::sort(near);
    std::vector<Nearby> out;
    // Of two aircraft with the same callsign, the nearer has it, as in `seen`.
    std::set<std::string> named;
    for (const auto& [range, a] : near) {
        if (!named.insert(a->callsign).second) continue;
        const rig::Enu to = rig::toEnu(*camera_, a->position);
        const double bearing = std::atan2(to.eastM, to.northM) * 180 / std::numbers::pi;
        out.push_back(
            {.callsign = a->callsign,
             .type = a->airframe.type,
             .headingDeg = std::isfinite(a->headingDeg) ? std::optional(a->headingDeg) : std::nullopt,
             .rangeM = range,
             .bearingDeg = bearing < 0 ? bearing + 360 : bearing,
             .altM = a->position.altM,
             .phase = phase(*a)});
    }
    std::size_t over = out.size() > most ? out.size() - most : 0;
    for (std::size_t i = out.size(); i-- > 0 && over > 0;)
        if (out[i].phase == Phase::Stand) {
            out.erase(out.begin() + static_cast<std::ptrdiff_t>(i));
            --over;
        }
    if (out.size() > most) out.resize(most);
    return out;
}

}  // namespace spyglass::sim
