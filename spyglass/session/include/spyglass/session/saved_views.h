#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/rig/geo.h"
#include "spyglass/session/session.h"

/// Named camera views, kept per airport (issue #44).
namespace spyglass::session {

/// An airport's ICAO code: four ASCII letters, upper-cased.
class Icao {
  public:
    /// `raw` upper-cased, or nothing unless it is exactly four ASCII letters.
    static std::optional<Icao> parse(std::string_view raw);

    /// Four upper-case letters.
    const std::string& value() const { return value_; }

    friend bool operator==(const Icao&, const Icao&) = default;

  private:
    explicit Icao(std::string value) : value_(std::move(value)) {}

    std::string value_;
};

/// The most characters a view's name has.
inline constexpr std::size_t kMaxViewNameLength = 32;

/// A saved view's name, as `tower` or `viewing-park`. Case doesn't matter, so it is kept lower-cased.
class ViewName {
  public:
    /// `raw` lower-cased, or nothing unless it is 1 to `kMaxViewNameLength` ASCII letters, digits, `-` and
    /// `_`.
    static std::optional<ViewName> parse(std::string_view raw);

    /// The lower-cased name.
    const std::string& value() const { return value_; }

    friend bool operator==(const ViewName&, const ViewName&) = default;

  private:
    explicit ViewName(std::string value) : value_(std::move(value)) {}

    std::string value_;
};

/// A view saved under a name.
struct NamedView {
    ViewName name;
    View view;
};

/// One airport's saved views, in the order first saved, and the one marked as its default.
struct AirportViews {
    Icao icao;
    std::vector<NamedView> views;
    /// Names one of `views`; nothing leaves the first as the default.
    std::optional<ViewName> marked;
};

/// The most airports with saved views, and the most views at one airport: the views file's limits.
inline constexpr std::size_t kMaxAirports = 500;
inline constexpr std::size_t kMaxViewsPerAirport = 100;

/// How near the camera must be to an airport's saved views for that airport to be the one in context.
inline constexpr double kNearbyM = 8000;

/// What `SavedViews::save` did.
enum class SaveResult {
    /// A new name at that airport.
    Added,
    /// The name was saved there before; its view is replaced, and stays where it was in the order.
    Replaced,
    /// The airport, or the file, is full.
    Full,
};

/// What `SavedViews::rename` did.
enum class RenameResult {
    Renamed,
    /// No view has the old name at that airport.
    Missing,
    /// A view has the new name there already; nothing changed.
    Taken,
};

/// What `SavedViews::merge` did with an airport's views.
struct Merged {
    /// The names of those added, as they are saved now.
    std::vector<ViewName> added;
    /// How many of `added` were renamed, as another view has their name.
    std::size_t renamed = 0;
    /// How many were there already, the same under the same name.
    std::size_t already = 0;
    /// How many didn't fit: the airport, or the file, is full.
    std::size_t full = 0;
};

/// Every airport's named views. Single-threaded.
class SavedViews {
  public:
    SavedViews() = default;

    /// The airports as read from the file. A repeated airport or name keeps its first, and a mark that
    /// names no view is dropped, so every airport read is one `save` could have made.
    explicit SavedViews(std::vector<AirportViews> airports);

    /// Saves `view` under `name` at `icao`.
    SaveResult save(const Icao& icao, const ViewName& name, const View& view);

    /// `save`, but a new name goes at `place` in the airport's order, or last if there are fewer views.
    SaveResult saveAt(std::size_t place, const Icao& icao, const ViewName& name, const View& view);

    /// Adds someone else's views of an airport, changing none already saved. One whose name another view has
    /// is saved as `<name>-2`, or the next number free. Their default is kept only if the airport is new.
    Merged merge(const AirportViews& theirs);

    /// The view saved as `name` at `icao`, if there is one.
    std::optional<View> find(const Icao& icao, const ViewName& name) const;

    /// Removes the view saved as `name` at `icao`, and its mark as default. False if there was none. An
    /// airport left with no views is removed.
    bool remove(const Icao& icao, const ViewName& name);

    /// Gives the view saved as `from` at `icao` the name `to`. It keeps its place in the order, and its mark
    /// as default.
    RenameResult rename(const Icao& icao, const ViewName& from, const ViewName& to);

    /// Marks `name` as the default at `icao`. False if no view is saved there under that name.
    bool markDefault(const Icao& icao, const ViewName& name);

    /// The view marked as default at `icao`, otherwise the first saved there; nothing with none saved.
    std::optional<ViewName> defaultView(const Icao& icao) const;

    /// `icao`'s views, or nothing if it has none.
    const AirportViews* at(const Icao& icao) const;

    /// Whether `icao` has a saved view within `kNearbyM` of `camera` over the ground.
    bool isNear(const Icao& icao, rig::GeoPoint camera) const;

    /// The only airport with a saved view within `kNearbyM` of `camera` over the ground; nothing if no
    /// airport has one, or several do.
    std::optional<Icao> nearby(rig::GeoPoint camera) const;

    /// Every airport with views, in the order first saved.
    const std::vector<AirportViews>& airports() const { return airports_; }

  private:
    AirportViews* mutableAt(const Icao& icao);

    std::vector<AirportViews> airports_;
};

}  // namespace spyglass::session
