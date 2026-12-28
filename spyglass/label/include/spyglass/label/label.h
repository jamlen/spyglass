#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/label/names.h"

/// What the label on the followed aircraft says and where it goes (ADR 0015), free of any OS header so
/// it is tested on the host. `overlay/` draws it.
namespace spyglass::label {

/// The label's text, UTF-8.
struct Card {
    /// The callsign.
    std::string callsign;
    /// The airline's ICAO designator, or the operator's where `airline` is its name, for the logo; empty when
    /// there is none.
    std::string airlineCode;
    /// The airline's name, or else the radio callsign, or the operator's name; empty when none is known.
    std::string airline;
    /// Where it flies from and to; nothing for a flight plan that doesn't say, or none.
    std::optional<Airport> origin, destination;
    /// The aircraft's type, "B38M"; empty when not known.
    std::string aircraft;
    /// How high it is, "1,700 ft"; empty when not known.
    std::string altitude;
    /// How far it is from the camera, "5 nm away".
    std::string distance;

    bool operator==(const Card&) const = default;
};

/// The codes a card is made from; empty where not known.
struct Flight {
    std::string_view callsign, origin, destination, aircraftType;
    /// What the pilot says on the radio, shown when the airline isn't known; empty when not known.
    std::string_view radioCallsign{};
    /// The ICAO designator of the airline operating the flight, shown when neither is known; or empty.
    std::string_view operatorCode{};
    /// The wake turbulence category, "M", for `labels radar`; empty when not known.
    std::string_view wake{};
};

/// The card for `flight`, `rangeM` metres from the camera and `altM` above sea level.
Card cardFor(const Flight& flight, double rangeM, std::optional<double> altM = std::nullopt);

/// Where the aircraft is in the sim's picture, measured from its centre in shares of the view's width as
/// the rig counts it (`rig::Intent::viewWidthPerRange`).
struct Spot {
    /// To the right of the centre.
    double rightShare = 0;
    /// Above the centre.
    double upShare = 0;
    /// How much of the width its wingspan fills.
    double spanShare = 0;

    bool operator==(const Spot&) const = default;
};

/// The label: what it says, and the aircraft it points at.
struct Label {
    Card card;
    Spot spot;

    bool operator==(const Label&) const = default;
};

/// The small label on an aircraft that isn't followed, for `labels all`. Its text is UTF-8.
struct Tag {
    std::string callsign;
    /// The aircraft's type, "B38M"; empty when not known.
    std::string aircraft;
    /// The airports it flies between, "IST - MAN"; empty when not known.
    std::string route;
    /// How high it is, "1,700 ft".
    std::string altitude;
    Spot spot;

    bool operator==(const Tag&) const = default;
};

/// The tag for `flight` at `spot`, `altM` above sea level.
Tag tagFor(const Flight& flight, double altM, const Spot& spot);

/// A size or a position in pixels.
struct Pixels {
    int x = 0, y = 0;

    bool operator==(const Pixels&) const = default;
};

/// How the card is laid out, in units: `width` across and, from the top, its pointer, the header with the
/// callsign, the route if known, and the details. `picture` is the height of the sim's picture in the same
/// units, so the card is a seventh of a 1440-pixel screen high. `overlay/` and `msfs/panel` both draw it so.
namespace layout {
inline constexpr float width = 300, pointer = 14, header = 38, route = 30, details = 28;
inline constexpr float picture = 1130;
}  // namespace layout

/// How a tag is laid out, in the same units: from the top, its pointer, the callsign and type, and the route
/// and altitude.
namespace tag_layout {
inline constexpr float width = 170, pointer = 9, header = 25, details = 21;
}  // namespace tag_layout

/// Whether `card` has a route to show.
inline bool hasRoute(const Card& card) { return card.origin || card.destination; }

/// `card`'s height in units, its pointer included.
float heightUnits(const Card& card);

/// The card's size for a picture `pictureHeight` pixels high: as large to the eye on any screen.
Pixels cardSize(const Card& card, int pictureHeight);

/// MSFS's field of view is vertical (0.8 rad at zoom 1), so the rig's view width (1.28 of the distance) is
/// this many times the picture's height, whatever its shape. X-Plane's is horizontal: the picture's width.
inline constexpr double kMsfsViewWidthPerHeight = 1.28 / 0.8;

/// Where a card goes over the sim's picture, both from its top left.
struct Placement {
    /// The card's top left corner, its pointer included.
    Pixels at;
    /// Whether the card is under the aircraft, with its pointer on top; otherwise it is over it.
    bool below = true;
    /// How far along the card its pointer is.
    int pointerX = 0;

    bool operator==(const Placement&) const = default;
};

/// How far below the aircraft's middle its picture may reach, as a share of its wingspan: engines and
/// wheels, and a wing dipped in a turn.
inline constexpr double kHalfHeightSpans = 0.2;

/// Where a card of `card` pixels goes over a picture of `picture` pixels, in which the rig's view width is
/// `viewWidthPx`: under the aircraft, or over it when there is no room, and always wholly in the picture
/// if it fits. Nothing when the aircraft is out of the picture.
std::optional<Placement> place(const Spot& spot, Pixels picture, double viewWidthPx, Pixels card);

/// A tag's size for a picture `pictureHeight` pixels high.
Pixels tagSize(int pictureHeight);

/// The most tags shown at once: the nearest aircraft's.
inline constexpr std::size_t kMostTags = 30;

/// Where the tags go, so that none covers another or the followed aircraft's card.
class TagPlacer {
  public:
    /// The place of each of `tags`, nearest aircraft first, in the same order; nothing for one out of the
    /// picture or with no room. A tag goes under its aircraft, or else over it. One shown last time gives
    /// way only when it is well covered, so that tags passing each other don't flicker.
    std::vector<std::optional<Placement>> place(const std::vector<Tag>& tags, Pixels picture,
                                                double viewWidthPx, const std::optional<Placement>& card,
                                                Pixels cardSize);

  private:
    // The callsigns shown last time, and whether each tag was under its aircraft.
    std::map<std::string, bool> shown_;
};

}  // namespace spyglass::label
