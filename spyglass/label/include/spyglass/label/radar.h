#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "spyglass/label/label.h"

/// The controller's label, for `labels radar` (ADR 0015 rule 14): a box beside the aircraft with a line to
/// it, the same on the aircraft followed and the others.
namespace spyglass::label {

/// Whether an aircraft goes up or down.
enum class Trend { Level, Climbing, Descending };

/// Works out each aircraft's `Trend` from its altitude, as injected traffic may not report its climb.
class Trends {
  public:
    using Clock = std::chrono::steady_clock;

    /// `callsign` is `altM` above sea level at `now`.
    void heard(const std::string& callsign, double altM, Clock::time_point now);

    /// Level until it has been heard for `kTrendOver`.
    Trend of(const std::string& callsign) const;

  private:
    struct Track {
        double altM;
        Clock::time_point since, heardAt;
        Trend trend = Trend::Level;
    };
    std::map<std::string, Track> tracks_;
};

/// How long a climb is measured over.
inline constexpr std::chrono::seconds kTrendOver{3};
/// An aircraft not heard for this long is forgotten.
inline constexpr std::chrono::seconds kTrendForget{10};
/// The slowest climb or descent that counts: 200 ft a minute.
inline constexpr double kLeastClimbMps = 200 * 0.3048 / 60;

/// What the box says, and the aircraft it points at.
struct RadarTag {
    std::string callsign;
    /// The wake turbulence category, "M"; empty when not known.
    std::string wake;
    /// The altitude in hundreds of feet, "A029"; empty when not known.
    std::string altitude;
    Trend trend = Trend::Level;
    /// The aircraft's type, "B38M"; empty when not known.
    std::string aircraft;
    /// Nautical miles from the camera, "4.4".
    std::string distance;
    /// It is the aircraft followed, whose box stands out.
    bool followed = false;
    Spot spot;

    bool operator==(const RadarTag&) const = default;
};

/// The box for `flight` at `spot`, `rangeM` metres from the camera and `altM` above sea level.
RadarTag radarTagFor(const Flight& flight, double rangeM, std::optional<double> altM, Trend trend,
                     const Spot& spot, bool followed);

/// How the box is laid out, in `layout`'s units: three lines of text inside a border, thinner on the
/// aircraft not followed.
namespace radar_layout {
inline constexpr float width = 170, height = 85, line = 23, border = 5, thinBorder = 2.5f, padding = 8,
                       text = 19;
}  // namespace radar_layout

/// The box's size for a picture `pictureHeight` pixels high.
Pixels radarSize(int pictureHeight);

/// Where a box and its line go over the sim's picture, all from its top left.
struct RadarPlacement {
    /// The box's top left corner.
    Pixels at;
    /// The line, from the box's corner to just short of the aircraft's middle.
    Pixels from, to;

    bool operator==(const RadarPlacement&) const = default;
};

/// Where the boxes go, so that none covers another.
class RadarPlacer {
  public:
    /// The place of each of `tags`, the aircraft followed first and then the nearest, in the same order;
    /// nothing for one out of the picture, or with no room unless it is followed. A box goes above its
    /// aircraft to the left, or else to another side. It keeps its side while it can, so that boxes passing
    /// each other don't flicker.
    std::vector<std::optional<RadarPlacement>> place(const std::vector<RadarTag>& tags, Pixels picture,
                                                     double viewWidthPx);

  private:
    // The sides of the boxes shown last time, by callsign.
    std::map<std::string, std::size_t> shown_;
};

}  // namespace spyglass::label
