#include "spyglass/label/look.h"

#include <cstdlib>
#include <utility>

namespace spyglass::label {

bool willDo(const Look& drawn, const Look& wanted) {
    const auto aligned = [](Pixels a, Pixels b) {
        return std::abs(a.x - b.x) <= 1 && std::abs(a.y - b.y) <= 1;
    };
    return drawn.what == wanted.what && drawn.night == wanted.night && drawn.size == wanted.size &&
           std::abs(drawn.pointerX - wanted.pointerX) <= 1 && drawn.below == wanted.below &&
           aligned(drawn.from, wanted.from) && aligned(drawn.to, wanted.to);
}

bool sameSide(const Look& was, const Look& next) {
    return was.what.index() == next.what.index() && was.below == next.below &&
           (was.from.x > 0) == (next.from.x > 0) && (was.from.y > 0) == (next.from.y > 0);
}

std::vector<Shown> Arranger::arrange(const std::optional<Label>& label, const std::vector<Tag>& tags,
                                     bool night, Pixels picture, double viewWidthPx) {
    std::vector<Shown> shown;
    const auto show = [&](const std::string& callsign, auto what, Pixels size, const Placement& p) {
        shown.push_back({.callsign = callsign,
                         .look = {.what = std::move(what),
                                  .night = night,
                                  .size = size,
                                  .pointerX = p.pointerX,
                                  .below = p.below,
                                  .from = {},
                                  .to = {}},
                         .at = p.at});
    };
    std::optional<Placement> card;
    Pixels size;
    if (label) {
        size = cardSize(label->card, picture.y);
        card = place(label->spot, picture, viewWidthPx, size);
    }
    if (card) show(label->card.callsign, label->card, size, *card);
    const auto places = tagPlacer_.place(tags, picture, viewWidthPx, card, size);
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (!places[i]) continue;
        Tag tag = tags[i];
        tag.spot = {};
        show(tags[i].callsign, std::move(tag), tagSize(picture.y), *places[i]);
    }
    return shown;
}

std::vector<Shown> Arranger::arrange(const std::vector<RadarTag>& tags, bool night, Pixels picture,
                                     double viewWidthPx) {
    std::vector<Shown> shown;
    const auto places = radarPlacer_.place(tags, picture, viewWidthPx);
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (!places[i]) continue;
        const RadarPlacement& p = *places[i];
        RadarTag tag = tags[i];
        tag.spot = {};
        shown.push_back({.callsign = tags[i].callsign,
                         .look = {.what = std::move(tag),
                                  .night = night,
                                  .size = radarSize(picture.y),
                                  .from = {p.from.x - p.at.x, p.from.y - p.at.y},
                                  .to = {p.to.x - p.at.x, p.to.y - p.at.y}},
                         .at = p.at});
    }
    return shown;
}

}  // namespace spyglass::label
