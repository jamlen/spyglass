#include "spyglass/label/radar.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

#include "geometry.h"

namespace spyglass::label {

namespace {

constexpr double kMetresPerNm = 1852.0;
constexpr double kMetresPerHundredFeet = 30.48;
// No aircraft is this high; past it the number is wrong.
constexpr double kMostHundreds = 9990;
// How far the line's ends are from the aircraft's middle across and down, in shares of its wingspan and then
// in units: clear of the fuselage, and the box clear of the wings.
constexpr double kNearSpans[] = {0.08, 0.1}, kNearUnits[] = {8, 10};
constexpr double kFarSpans[] = {0.1, 0.2}, kFarUnits[] = {40, 46};
// How much of its height a box already shown may be covered by before it moves.
constexpr double kSlackShare = 0.25;

// Which way each side is from the aircraft: right and down are positive. In order of preference.
constexpr std::array<Pixels, 4> kSides{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};

std::string altitudeText(std::optional<double> altM) {
    if (!altM) return "";
    const double hundreds = *altM / kMetresPerHundredFeet;
    if (!(std::abs(hundreds) <= kMostHundreds)) return "";
    char buf[32];
    std::snprintf(buf, sizeof buf, "A%03ld", std::lround(hundreds));
    return buf;
}

std::string distanceText(double rangeM) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", rangeM / kMetresPerNm);
    return buf;
}

// Where the box and its line go on `side` of the aircraft at (x, y).
RadarPlacement placeOn(Pixels side, double x, double y, double spanPx, double scale, Pixels size) {
    const auto off = [&](std::size_t axis, const double* spans, const double* units) {
        return spans[axis] * spanPx + units[axis] * scale;
    };
    RadarPlacement p;
    p.to = {px(x + side.x * off(0, kNearSpans, kNearUnits)), px(y + side.y * off(1, kNearSpans, kNearUnits))};
    p.from = {px(x + side.x * off(0, kFarSpans, kFarUnits)), px(y + side.y * off(1, kFarSpans, kFarUnits))};
    p.at = {side.x < 0 ? p.from.x - size.x : p.from.x, side.y < 0 ? p.from.y - size.y : p.from.y};
    return p;
}

// `p` with its box moved into the picture, and the line with it.
RadarPlacement movedInside(RadarPlacement p, Pixels picture, Pixels size) {
    const Pixels at{within(p.at.x, picture.x - size.x), within(p.at.y, picture.y - size.y)};
    p.from = {p.from.x + at.x - p.at.x, p.from.y + at.y - p.at.y};
    p.at = at;
    return p;
}

bool isInside(Pixels at, Pixels picture, Pixels size) {
    return at.x >= 0 && at.y >= 0 && at.x + size.x <= picture.x && at.y + size.y <= picture.y;
}

}  // namespace

void Trends::heard(const std::string& callsign, double altM, Clock::time_point now) {
    std::erase_if(tracks_, [&](const auto& t) { return now - t.second.heardAt > kTrendForget; });
    if (!std::isfinite(altM)) return;
    const auto [i, isNew] = tracks_.try_emplace(callsign, Track{altM, now, now});
    Track& t = i->second;
    t.heardAt = now;
    if (isNew || now - t.since < kTrendOver) return;
    const double mps = (altM - t.altM) / std::chrono::duration<double>(now - t.since).count();
    t.trend = mps >= kLeastClimbMps    ? Trend::Climbing
              : mps <= -kLeastClimbMps ? Trend::Descending
                                       : Trend::Level;
    t.altM = altM;
    t.since = now;
}

Trend Trends::of(const std::string& callsign) const {
    const auto i = tracks_.find(callsign);
    return i == tracks_.end() ? Trend::Level : i->second.trend;
}

RadarTag radarTagFor(const Flight& flight, double rangeM, std::optional<double> altM, Trend trend,
                     const Spot& spot, bool followed) {
    return {.callsign = std::string(flight.callsign),
            .wake = std::string(flight.wake),
            .altitude = altitudeText(altM),
            .trend = trend,
            .aircraft = std::string(flight.aircraftType),
            .distance = distanceText(rangeM),
            .followed = followed,
            .spot = spot};
}

Pixels radarSize(int pictureHeight) {
    const float scale = scaleFor(pictureHeight);
    return {px(radar_layout::width * scale), px(radar_layout::height * scale)};
}

std::vector<std::optional<RadarPlacement>> RadarPlacer::place(const std::vector<RadarTag>& tags,
                                                              Pixels picture, double viewWidthPx) {
    const Pixels size = radarSize(picture.y);
    const double scale = scaleFor(picture.y);
    std::vector<Pixels> taken;
    std::map<std::string, std::size_t> shown;
    std::vector<std::optional<RadarPlacement>> places(tags.size());
    for (std::size_t i = 0; i < tags.size() && taken.size() < kMostTags; ++i) {
        const Spot& spot = tags[i].spot;
        const double x = picture.x / 2.0 + spot.rightShare * viewWidthPx;
        const double y = picture.y / 2.0 - spot.upShare * viewWidthPx;
        // Also false for a number that isn't finite.
        if (!(x >= 0 && x <= picture.x && y >= 0 && y <= picture.y)) continue;
        // Past the picture's own size a span makes no difference, but could overflow the pixels.
        const double spanPx = std::min(spot.spanShare * viewWidthPx, 10.0 * picture.x);
        if (!std::isfinite(spanPx)) continue;

        const auto was = shown_.find(tags[i].callsign);
        const std::size_t first = was == shown_.end() ? 0 : was->second;
        const auto take = [&](const RadarPlacement& p, std::size_t side) {
            places[i] = p;
            taken.push_back(p.at);
            shown[tags[i].callsign] = side;
        };
        for (std::size_t n = 0; n <= kSides.size() && !places[i]; ++n) {
            // The side it had, and then each in order.
            const std::size_t side = n == 0 ? first : n - 1;
            const auto p = placeOn(kSides[side], x, y, spanPx, scale, size);
            const int slack = was != shown_.end() && n == 0 ? px(kSlackShare * size.y) : 0;
            const bool clear = std::ranges::none_of(taken, [&](Pixels other) {
                const Pixels over = overlap(p.at, size, other, size);
                return std::min(over.x, over.y) > slack;
            });
            if (clear && isInside(p.at, picture, size)) take(p, side);
        }
        if (!places[i] && tags[i].followed)
            take(movedInside(placeOn(kSides[first], x, y, spanPx, scale, size), picture, size), first);
    }
    shown_ = std::move(shown);
    return places;
}

}  // namespace spyglass::label
