#include "spyglass/label/label.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "geometry.h"

namespace spyglass::label {

namespace {

constexpr double kMetresPerNm = 1852.0;
constexpr double kFeetPerMetre = 1 / 0.3048;
// No aircraft is this high; past it the number is wrong.
constexpr double kMostFeet = 999'000;
// The gap between the aircraft and the pointer, and the least between the pointer and the card's corner,
// as shares of the card's width.
constexpr double kGapShare = 0.03;
constexpr double kPointerInsetShare = 0.08;
// How much of its height a tag already shown may be covered by before it gives way.
constexpr double kSlackShare = 0.25;

std::string distanceText(double rangeM) {
    const double nm = rangeM / kMetresPerNm;
    char buf[32];
    // 9.95 and over would round to "10.0".
    std::snprintf(buf, sizeof buf, nm < 9.95 ? "%.1f nm away" : "%.0f nm away", nm);
    return buf;
}

// To the nearest 100 ft, and to 10 near the ground, where a landing or a climb shows.
std::string altitudeText(std::optional<double> altM) {
    if (!altM) return "";
    const double feet = *altM * kFeetPerMetre;
    if (!(std::abs(feet) <= kMostFeet)) return "";
    const double step = feet < 1000 ? 10 : 100;
    const auto rounded = std::lround(feet / step) * std::lround(step);
    char buf[32];
    if (rounded >= 1000)
        std::snprintf(buf, sizeof buf, "%ld,%03ld ft", rounded / 1000, rounded % 1000);
    else
        std::snprintf(buf, sizeof buf, "%ld ft", rounded);
    return buf;
}

std::optional<Airport> airport(std::string_view icao) {
    if (icao.empty()) return std::nullopt;
    return airportOf(icao);
}

std::string routeText(std::string_view origin, std::string_view destination) {
    if (origin.empty() && destination.empty()) return "";
    const auto code = [](std::string_view icao) { return icao.empty() ? "?" : airportOf(icao).code; };
    return code(origin) + " - " + code(destination);
}

// `place`, on the side of the aircraft named, or the one with room.
std::optional<Placement> placeOn(std::optional<bool> below, const Spot& spot, Pixels picture,
                                 double viewWidthPx, Pixels card) {
    const double x = picture.x / 2.0 + spot.rightShare * viewWidthPx;
    const double y = picture.y / 2.0 - spot.upShare * viewWidthPx;
    // Also false for a number that isn't finite.
    if (!(x >= 0 && x <= picture.x && y >= 0 && y <= picture.y)) return std::nullopt;

    const double away = spot.spanShare * kHalfHeightSpans * viewWidthPx + kGapShare * card.x;
    if (!std::isfinite(away)) return std::nullopt;
    const double roomBelow = picture.y - (y + away), roomAbove = y - away;
    Placement p;
    if (below && (*below ? roomBelow : roomAbove) < card.y) return std::nullopt;
    p.below = below ? *below : roomBelow >= card.y || roomBelow >= roomAbove;
    p.at.x = within(px(x - card.x / 2.0), picture.x - card.x);
    // Kept near the picture first, so a huge span can't overflow the pixels.
    p.at.y = within(px(p.below ? std::min(y + away, 1.0 * picture.y) : std::max(y - away, 0.0) - card.y),
                    picture.y - card.y);
    const int inset = px(kPointerInsetShare * card.x);
    p.pointerX = std::clamp(px(x) - p.at.x, inset, std::max(inset, card.x - inset));
    return p;
}

}  // namespace

Tag tagFor(const Flight& flight, double altM, const Spot& spot) {
    return {.callsign = std::string(flight.callsign),
            .aircraft = std::string(flight.aircraftType),
            .route = routeText(flight.origin, flight.destination),
            .altitude = altitudeText(altM),
            .spot = spot};
}

Card cardFor(const Flight& flight, double rangeM, std::optional<double> altM) {
    std::string code = airlineCodeOf(flight.callsign).value_or("");
    std::string name = airlineNamed(code).value_or(std::string(flight.radioCallsign));
    if (name.empty()) {
        if (auto flownBy = airlineNamed(flight.operatorCode)) {
            code = flight.operatorCode;
            name = std::move(*flownBy);
        }
    }
    return {.callsign = std::string(flight.callsign),
            .airlineCode = std::move(code),
            .airline = std::move(name),
            .origin = airport(flight.origin),
            .destination = airport(flight.destination),
            .aircraft = std::string(flight.aircraftType),
            .altitude = altitudeText(altM),
            .distance = distanceText(rangeM)};
}

float heightUnits(const Card& c) {
    return layout::pointer + layout::header + (hasRoute(c) ? layout::route : 0) + layout::details;
}

Pixels cardSize(const Card& card, int pictureHeight) {
    const float scale = scaleFor(pictureHeight);
    return {px(layout::width * scale), px(heightUnits(card) * scale)};
}

std::optional<Placement> place(const Spot& spot, Pixels picture, double viewWidthPx, Pixels card) {
    return placeOn(std::nullopt, spot, picture, viewWidthPx, card);
}

Pixels tagSize(int pictureHeight) {
    const float scale = scaleFor(pictureHeight);
    return {px(tag_layout::width * scale),
            px((tag_layout::pointer + tag_layout::header + tag_layout::details) * scale)};
}

std::vector<std::optional<Placement>> TagPlacer::place(const std::vector<Tag>& tags, Pixels picture,
                                                       double viewWidthPx,
                                                       const std::optional<Placement>& card,
                                                       Pixels cardSize) {
    const Pixels size = tagSize(picture.y);
    std::vector<Pixels> taken;
    std::map<std::string, bool> shown;
    // Whether a tag at `at` keeps clear of the others, but for `slack` pixels.
    const auto clear = [&](Pixels at, int slack) {
        if (card) {
            const Pixels over = overlap(at, size, card->at, cardSize);
            if (std::min(over.x, over.y) > slack) return false;
        }
        return std::ranges::none_of(taken, [&](Pixels other) {
            const Pixels over = overlap(at, size, other, size);
            return std::min(over.x, over.y) > slack;
        });
    };
    std::vector<std::optional<Placement>> places(tags.size());
    for (std::size_t i = 0; i < tags.size() && taken.size() < kMostTags; ++i) {
        const auto was = shown_.find(tags[i].callsign);
        const bool first = was == shown_.end() || was->second;
        for (const bool below : {first, !first}) {
            const auto p = placeOn(below, tags[i].spot, picture, viewWidthPx, size);
            const bool stays = was != shown_.end() && was->second == below;
            if (!p || !clear(p->at, stays ? px(kSlackShare * size.y) : 0)) continue;
            places[i] = p;
            taken.push_back(p->at);
            shown[tags[i].callsign] = below;
            break;
        }
    }
    shown_ = std::move(shown);
    return places;
}

}  // namespace spyglass::label
