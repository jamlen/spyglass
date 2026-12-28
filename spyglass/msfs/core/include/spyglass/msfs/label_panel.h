#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/label/label.h"
#include "spyglass/label/radar.h"

/// Spyglass's side of the label panel in MSFS's picture (ADR 0015, `msfs/panel`), free of SimConnect so it
/// is tested on the host: what to tell the panel, and when.
namespace spyglass::msfs {

/// The CommBus events Spyglass and the panel send each other.
inline constexpr const char* kLabelEvent = "SpyglassLabel";
inline constexpr const char* kLabelPanelEvent = "SpyglassLabelPanel";
/// Asks the panel's script in MSFS's toolbar to open it.
inline constexpr const char* kLabelOpenEvent = "SpyglassLabelOpen";

/// How often the panel is told where the label goes, at most.
inline constexpr std::chrono::milliseconds kLabelEvery{50};
/// How often it is told again though nothing changed. The panel hides a label it stops hearing about.
inline constexpr std::chrono::milliseconds kLabelResend{1000};
/// The panel is gone once it has been quiet this long. It speaks once a second.
inline constexpr std::chrono::milliseconds kPanelQuiet{3500};
/// How often MSFS is asked to open the panel while it is wanted and closed.
inline constexpr std::chrono::milliseconds kPanelAskEvery{2000};
/// How long the panel may take to open before it is taken as not going to.
inline constexpr std::chrono::milliseconds kPanelOpensWithin{6000};

/// The conversation with the panel.
class LabelPanel {
  public:
    using Clock = std::chrono::steady_clock;

    /// Takes the panel's `message`: the size of the picture it covers, or none while it is closed. False
    /// for a message it can't read.
    bool received(std::string_view message, Clock::time_point now);

    /// Whether the panel is open in MSFS, so a label given to `next` is seen.
    bool open(Clock::time_point now) const;

    /// Says whether there are labels to show. True when it is time to ask MSFS to open the panel for them.
    bool askToOpen(bool wanted, Clock::time_point now);

    /// Whether the panel is wanted and closed, but may still open.
    bool opening(Clock::time_point now) const;

    /// What the script in MSFS's toolbar last said, once: for the log.
    std::optional<std::string> toolbarSaid();

    /// The message to send now to have the panel show `label`, or hide it, and `tags`, nearest first, dark
    /// for `night`; nothing while the panel isn't open or knows already.
    std::optional<std::string> next(const std::optional<label::Label>& label,
                                    const std::vector<label::Tag>& tags, bool night, Clock::time_point now);

    /// As the other `next`, with `radar`'s boxes instead, the aircraft followed first and then the nearest.
    std::optional<std::string> next(const std::vector<label::RadarTag>& radar, bool night,
                                    Clock::time_point now);

    /// MSFS closed, and the panel with it.
    void reset();

  private:
    std::string messageFor(const std::optional<label::Label>& label, const std::vector<label::Tag>& tags,
                           bool night);
    std::string messageFor(const std::vector<label::RadarTag>& radar, bool night);
    // Whether the panel may be sent something now.
    bool due(Clock::time_point now) const;
    // `message`, unless the panel knows it already.
    std::optional<std::string> unlessKnown(std::string message, Clock::time_point now);

    label::Pixels picture_;
    label::TagPlacer placer_;
    label::RadarPlacer radarPlacer_;
    std::optional<Clock::time_point> heardAt_, sentAt_;
    // Since when it has been wanted, and when MSFS was last asked to open it.
    std::optional<Clock::time_point> wantedAt_, askedAt_;
    std::optional<std::string> toolbarSaid_;
    std::string sent_;
};

}  // namespace spyglass::msfs
