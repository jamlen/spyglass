#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "spyglass/label/look.h"

namespace spyglass::xplane {

/// How the picture's pixels lie in X-Plane's 2-D drawing coordinates, which its user interface scale
/// stretches.
struct Scale {
    /// The picture's height in those coordinates, which start at its bottom left.
    float height;
    /// The screen's own pixels to each.
    float pixels;
};

/// Draws the labels in X-Plane's own picture (ADR 0015 rule 15), so a stream of X-Plane has them. On Windows
/// only: elsewhere it never starts.
class LabelDrawer {
  public:
    /// `log` takes a line for X-Plane's log.
    explicit LabelDrawer(std::function<void(const std::string&)> log);
    ~LabelDrawer();
    LabelDrawer(const LabelDrawer&) = delete;
    LabelDrawer& operator=(const LabelDrawer&) = delete;

    /// Whether labels can be drawn from now on.
    bool start();

    /// Draws `labels` and no others. Only in a 2-D drawing callback of X-Plane's.
    void draw(const std::vector<label::Shown>& labels, Scale scale);

    /// Frees everything `start` and `draw` made.
    void stop();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace spyglass::xplane
