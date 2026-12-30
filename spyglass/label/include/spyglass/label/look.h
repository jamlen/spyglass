#pragma once

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "spyglass/label/label.h"
#include "spyglass/label/radar.h"

/// The labels ready to draw, whatever draws them: Spyglass's own windows or X-Plane's plugin.
namespace spyglass::label {

/// What a label's picture shows, wherever it is in the sim's.
struct Look {
    /// Without its spot, which changes all the time.
    std::variant<Card, Tag, RadarTag> what;
    bool night = false;
    /// The size of the card, the tag or the box.
    Pixels size;
    /// A card's or a tag's pointer.
    int pointerX = 0;
    bool below = true;
    /// The ends of a controller's line, from the box's corner.
    Pixels from, to;
};

/// Whether `drawn` will do for `wanted`. A line a pixel out isn't seen, and its ends are rounded apart from
/// the box's corner, so it would be drawn anew all the time.
bool willDo(const Look& drawn, const Look& wanted);

/// Whether a label with the look `next` is on the same side of its aircraft as with `was`: it jumps to
/// another.
bool sameSide(const Look& was, const Look& next);

/// A label to show, and where the corner of its card, tag or box goes in the sim's picture.
struct Shown {
    std::string callsign;
    Look look;
    Pixels at;
};

/// Finds the labels their places, keeping each where it was while it can.
class Arranger {
  public:
    /// The followed aircraft's `label` and the others' `tags`, nearest first, but those with no place, in a
    /// picture of `picture` pixels in which the rig's view width is `viewWidthPx`. Dark for `night`.
    std::vector<Shown> arrange(const std::optional<Label>& label, const std::vector<Tag>& tags, bool night,
                               Pixels picture, double viewWidthPx);

    /// The same for controller's boxes, the followed aircraft's first.
    std::vector<Shown> arrange(const std::vector<RadarTag>& tags, bool night, Pixels picture,
                               double viewWidthPx);

  private:
    TagPlacer tagPlacer_;
    RadarPlacer radarPlacer_;
};

}  // namespace spyglass::label
