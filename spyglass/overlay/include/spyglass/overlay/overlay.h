#pragma once

#include <spdlog/logger.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include "spyglass/label/label.h"
#include "spyglass/label/radar.h"
#include "spyglass/sim/report.h"

namespace spyglass::overlay {

/// The clock the overlay is driven by.
using Clock = std::chrono::steady_clock;

/// How often the sim's window is looked for and the labels restacked.
inline constexpr Clock::duration kUpdateEvery = std::chrono::milliseconds(50);

/// How often the labels are moved on their way to where the sim last said, so that they follow a pan
/// smoothly: more often than a screen shows.
inline constexpr Clock::duration kMoveEvery = std::chrono::milliseconds(5);

/// How often a sim window that wasn't found is looked for again.
inline constexpr Clock::duration kFindEvery = std::chrono::seconds(2);

/// The labels (ADR 0015), each a see-through window of Spyglass's own, laid over the sim's, which takes no
/// clicks and never the focus. Use it on one thread; `show` also runs its messages.
class Overlay {
  public:
    /// `logos` is the folder of airline logos, `<ICAO designator>.png` each. An airline without one, or
    /// a folder that isn't there, has its name in text instead.
    Overlay(spdlog::logger& log, std::filesystem::path logos);
    ~Overlay();
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    /// Shows the followed aircraft's `label` and the others' `tags`, nearest first, over `sim`'s window, dark
    /// for `night`; with neither, nothing. Cheap to call on every loop pass.
    void show(const std::optional<label::Label>& label, const std::vector<label::Tag>& tags, bool night,
              sim::Sim sim, Clock::time_point now);

    /// As the other `show`, with controller's boxes, the followed aircraft's first.
    void show(const std::vector<label::RadarTag>& tags, bool night, sim::Sim sim, Clock::time_point now);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace spyglass::overlay
