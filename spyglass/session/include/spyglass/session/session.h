#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "spyglass/rig/callsign.h"
#include "spyglass/rig/geo.h"
#include "spyglass/rig/rig.h"
#include "spyglass/session/ownership.h"

namespace spyglass::session {

/// Where a target selection came from (ADR 0005, ADR 0009).
enum class Source {
    /// The EuroScope plugin.
    EuroScope,
    /// The browser extension: one source however many tabs it reads.
    Browser,
    /// Spyglass's own console (ADR 0007).
    Console,
    /// Whoever is transmitting (ADR 0023).
    Voice,
};

/// A camera view: where the camera is, where it looks, and its zoom. Only valid views exist.
class View {
  public:
    /// The view, or nothing unless every number is finite, latitude is within ±90°, longitude within
    /// ±180°, heading at least 0 and under 360, pitch within ±90° and zoom over 0.
    static std::optional<View> make(rig::GeoPoint camera, rig::Aim aim, double zoom);

    /// Where the camera is.
    rig::GeoPoint camera() const { return camera_; }
    /// Where the camera looks when there is no target to follow.
    rig::Aim aim() const { return aim_; }
    /// As `rig::Intent::zoom`.
    double zoom() const { return zoom_; }

  private:
    View(rig::GeoPoint camera, rig::Aim aim, double zoom) : camera_(camera), aim_(aim), zoom_(zoom) {}

    rig::GeoPoint camera_;
    rig::Aim aim_;
    double zoom_;
};

/// The limits of `Range`, in nautical miles. MSFS finds aircraft only within 40 km (21.6 NM) of the
/// user's own, so a longer range would promise what it can't follow.
inline constexpr double kShortestRangeNm = 1;
inline constexpr double kLongestRangeNm = 20;
/// The range until the user sets one: from a tower, nearer than that cut off aircraft still worth
/// watching.
inline constexpr double kStandardRangeNm = 5;

/// How far away a target can be and still be followed (issue #11), from `kShortestRangeNm` to
/// `kLongestRangeNm`.
class Range {
  public:
    /// `kStandardRangeNm`.
    static Range standard();

    /// `nm` nautical miles, or nothing if that is outside the limits.
    static std::optional<Range> nauticalMiles(double nm);

    /// The limit in metres.
    double metres() const;
    /// The limit in nautical miles.
    double nm() const { return nm_; }

  private:
    explicit Range(double nm) : nm_(nm) {}

    double nm_;
};

/// How long a target is watched between range readings that are compared to see if it is moving away.
inline constexpr ownership::Clock::duration kRangeTrendWindow = std::chrono::seconds(2);

/// How much further a target must get over `kRangeTrendWindow` to count as moving away: less is
/// jitter, or an aircraft holding or taxiing.
inline constexpr double kMovingAwayM = 50;

/// The aircraft a selection names.
struct Target {
    rig::Callsign callsign;
    /// Dropped for being beyond the range and moving away (issue #11): the session no longer asks the
    /// rig to follow it.
    bool outOfRange = false;
};

/// The latest selection, for the tray and console to show.
struct Selection {
    /// The source that made it.
    Source source;
    /// The aircraft it names, or nothing if the source selected none.
    std::optional<Target> target;
};

/// Decides what the camera should follow (ADR 0008 rule 3): the latest change from any source,
/// unless that target has gone out of range. Single-threaded: the app calls it from one thread.
class Session {
  public:
    /// The camera stays at `home`, and looks along its aim when there is no target to follow.
    Session(View home, Range range) : home_(home), range_(range) {}

    /// No view yet: until `moveTo`, there is no intent (ADR 0007 rule 4 takes the sim's view).
    explicit Session(Range range) : range_(range) {}

    /// The camera moves to `view`; the selection is kept.
    void moveTo(View view) { home_ = view; }

    /// No view again: the next intent takes the sim's view (ADR 0007 rule 4); the selection is kept.
    void forgetView() { home_.reset(); }

    /// Where the camera is, or nothing before the first `moveTo` of a session made without a view.
    const std::optional<View>& view() const { return home_; }

    /// `source` reports `callsign`, or none, as its selection. A report that repeats the source's
    /// previous one is not a change and is ignored (ADR 0005 rule 4); a change becomes the selection.
    /// Selecting the aircraft that was dropped for range leaves it dropped.
    void select(Source source, std::optional<rig::Callsign> callsign);

    /// `source` chose `callsign` on purpose (the console's track): it becomes the selection even if it
    /// repeats the last one, and is followed again and measured afresh if it had been dropped.
    void choose(Source source, const rig::Callsign& callsign);

    /// `source` chose no aircraft on purpose (a typed `none`): as `choose`, there is then no selection
    /// even if the source's last report was none too.
    void chooseNone(Source source);

    /// `source` went away (ADR 0009). If it made the latest selection, there is no selection. Its
    /// previous report is forgotten, so its first report after it comes back is a change.
    void sourceGone(Source source);

    /// The rig reported `rangeM` metres to `callsign` at `now`: to the aircraft, or to where it was
    /// last found. The selected target is followed at any range while it closes in, so an arrival is
    /// watched from afar; it is dropped once it is beyond the range and has moved away by more than
    /// `kMovingAwayM` over `kRangeTrendWindow`, or if the range isn't a finite number. Reports for any
    /// other aircraft are stale and ignored. The caller pairs each report
    /// with the `Intent::target` the rig stepped with; a report that arrives later, as X-Plane's will
    /// (ADR 0008 rule 5), needs the link to say which selection it belongs to.
    void targetRange(const rig::Callsign& callsign, double rangeM, ownership::Clock::time_point now);

    /// Follow targets out to `range` from now on. If it is longer than before and the selected target
    /// was dropped for range, the target is followed again and measured afresh. Returns whether it is.
    bool setRange(Range range);

    /// The latest selection, or nothing before the first one and after its source went away.
    const std::optional<Selection>& selection() const { return selection_; }

    /// The selected target, unless it was dropped for range.
    std::optional<rig::Callsign> followed() const;

    /// What the rig should do now: the view, with `followed()`. Nothing while there is no view.
    std::optional<rig::Intent> intent() const;

  private:
    struct Report {
        std::optional<rig::Callsign> callsign;
    };

    // The reading the selected target's trend is measured from.
    struct RangeReading {
        double metres;
        ownership::Clock::time_point at;
    };

    static constexpr std::size_t kSources = 4;

    std::optional<View> home_;
    Range range_;
    std::optional<Selection> selection_;
    std::array<std::optional<Report>, kSources> lastReport_;
    std::optional<RangeReading> trendFrom_;
};

}  // namespace spyglass::session
