#pragma once

#include <algorithm>
#include <cmath>

#include "spyglass/label/label.h"

/// Sums that every kind of label is placed with.
namespace spyglass::label {

inline int px(double v) { return static_cast<int>(std::lround(v)); }

/// `v` in [0, most], or 0 when there is no room.
inline int within(int v, int most) { return std::clamp(v, 0, std::max(most, 0)); }

/// Pixels to a unit, in a picture `pictureHeight` pixels high.
inline float scaleFor(int pictureHeight) {
    return std::max(static_cast<float>(pictureHeight) / layout::picture, 0.6f);
}

/// How much two boxes overlap across and down, 0 or less when they don't.
inline Pixels overlap(Pixels a, Pixels aSize, Pixels b, Pixels bSize) {
    return {std::min(a.x + aSize.x, b.x + bSize.x) - std::max(a.x, b.x),
            std::min(a.y + aSize.y, b.y + bSize.y) - std::max(a.y, b.y)};
}

}  // namespace spyglass::label
