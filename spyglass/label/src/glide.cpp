#include "spyglass/label/glide.h"

#include <algorithm>

#include "geometry.h"

namespace spyglass::label {

Pace::Clock::duration Pace::heard(Clock::time_point now) {
    // Reports come unevenly, by a frame of the sim's: the longest wait lately counts, so that a label isn't
    // often there early.
    const Clock::duration lately = glide_ * 97 / 100;
    glide_ = std::clamp<Clock::duration>(std::max(now - heardAt_, lately), kLeastGlide, kMostGlide);
    heardAt_ = now;
    return glide_;
}

void Glide::go(Pixels to, Clock::time_point now, Clock::duration takes) {
    if (to == to_) return;
    from_ = pointAt(now);
    to_ = to;
    leftAt_ = now;
    takes_ = takes;
}

void Glide::jump(Pixels to) {
    to_ = to;
    takes_ = {};
}

Pixels Glide::at(Clock::time_point now) const {
    const Point p = pointAt(now);
    return {px(p.x), px(p.y)};
}

Glide::Point Glide::pointAt(Clock::time_point now) const {
    const Point to{static_cast<double>(to_.x), static_cast<double>(to_.y)};
    if (now - leftAt_ >= takes_) return to;
    const double share = std::chrono::duration<double>(now - leftAt_) / takes_;
    return {from_.x + (to.x - from_.x) * share, from_.y + (to.y - from_.y) * share};
}

}  // namespace spyglass::label
