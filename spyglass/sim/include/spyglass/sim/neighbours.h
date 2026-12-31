#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spyglass/rig/geo.h"
#include "spyglass/rig/rig.h"
#include "spyglass/sim/report.h"

/// Which other aircraft are near the camera and where they are in its view, worked out the same way for both
/// sims: in MSFS's core and in X-Plane's plugin.
namespace spyglass::sim {

/// The clock `Neighbours` is driven by.
using Clock = std::chrono::steady_clock;

/// `labels all` labels the aircraft this near the camera, in metres: 3 NM.
inline constexpr double kNearM = 3 * 1852.0;
/// Those flying have a label from further out, in metres: 10 NM, about where an arrival joins final.
inline constexpr double kNearFlyingM = 10 * 1852.0;
/// An aircraft is flying once it is this fast, in metres a second, and until it is slower than the second:
/// faster than any taxis, and about as slow as an airliner lands or takes off.
inline constexpr double kFlyingMps = 40, kLandedMps = 30;
/// An aircraft lower than this above the ground is on it, in metres: its position is some metres above its
/// wheels, and the sim's ground needn't be quite where the pilot's is.
inline constexpr double kOnGroundM = 10;
/// One on the ground is departing once it is this fast, in metres a second (30 kt), and until it is slower
/// than the second (25 kt). Nothing here knows where the runways are.
inline constexpr double kDepartingMps = 15.4, kTaxiMps = 12.9;
/// One is on approach once it comes down below this height above the ground, in metres (4,000 ft), and until
/// it climbs or lands. No sim says which are: an arrival levels off on the way, and a departure only climbs.
inline constexpr double kApproachM = 1200;
/// It comes down or climbs at this rate or more, in metres a second (300 ft/min), over `kClimbTimed`.
inline constexpr double kClimbMps = 1.5;
inline constexpr Clock::duration kClimbTimed = std::chrono::seconds(4);
/// An aircraft within this many times its distance above is followed every frame, so it is known when it
/// comes near.
inline constexpr double kNearMargin = 1.2;
/// The most aircraft followed every frame for their labels: those in the picture first, and of these the ones
/// flying, then the nearest.
inline constexpr std::size_t kMostNear = 60;
/// An aircraft this near the user's, in metres, is the user's own: it has no label, as its ATC ID needn't be
/// the callsign it flies under.
inline constexpr double kOwnWithinM = 25;
/// An aircraft is active once it has moved this far, in metres: a push back is enough.
inline constexpr double kActiveM = 15;
/// How long it stays active without moving that far again: longer than most waits at a holding point.
inline constexpr Clock::duration kActiveFor = std::chrono::minutes(5);
/// How often MSFS is asked for a listing.
inline constexpr Clock::duration kListEvery = std::chrono::seconds(2);
/// The largest radius SimConnect lists aircraft within, in metres.
inline constexpr double kMostScanRadiusM = 200'000;

/// How the sims differ, for `Neighbours`.
struct NeighbourTuning {
    /// How long an aircraft may go without an update before its label goes.
    Clock::duration stale;
    /// How far ahead of the last frame a label is put, in seconds: about as long as it takes to be drawn.
    double leadSeconds;
    /// How far above the sim's position the middle of an aircraft is, as a share of its wingspan.
    double aimAboveSpan;
};

/// The aircraft near the camera, for `labels all` (ADR 0015). A sim that lists all its aircraft every frame
/// needs only `want`, `at`, `listed`, `framed` and `seen`.
class Neighbours {
  public:
    explicit Neighbours(NeighbourTuning tuning) : tuning_(tuning) {}

    /// Look for them to give `seen`, or `around` out to `aroundM` metres from the camera, or both; with
    /// neither, stop and forget them.
    void want(bool seen, std::optional<double> aroundM = std::nullopt);

    /// The time, for staleness and scans.
    void at(Clock::time_point now);

    /// Whether to list the aircraft now: at most every `kListEvery` while wanted, once it is known where the
    /// camera and the user's aircraft are.
    bool scanDue();

    /// Where the user's aircraft is this frame.
    void user(rig::GeoPoint position) { user_ = position; }

    /// How far from the camera the followed aircraft is, for a listing to include it when `around` is wanted.
    void reach(std::optional<double> targetM) { targetM_ = targetM; }

    /// How far around the user's aircraft to list to find those near the camera, and the followed one.
    std::uint32_t scanRadiusM() const;

    /// One aircraft from a listing, its true heading NaN when not known. One whose `name` isn't a callsign is
    /// left out. `aboveGroundM` is its height, 0 when the sim says that it is on the ground.
    void listed(std::uint32_t objectId, std::string_view name, rig::GeoPoint position, rig::Airframe airframe,
                double headingDeg, std::optional<double> aboveGroundM = std::nullopt);

    /// This frame's position and true heading of `objectId`.
    void moved(std::uint32_t objectId, rig::GeoPoint position, double headingDeg);

    /// The objects to follow every frame: none for `around` alone, as a listing is often enough for it.
    std::vector<std::uint32_t> followed() const;

    /// A new frame. `soon` is the camera's shot `NeighbourTuning::leadSeconds` after it (`rig::Rig::soon`),
    /// in a view as wide as `rig::Intent::viewWidthPerRange` says.
    void framed(rig::GeoPoint camera, const rig::Shot& soon, double viewWidthPerRange);

    /// Those within `kNearM` of the camera, or `kNearFlyingM` when flying, and in front of it, but `target`
    /// and the user's own. Those flying come first, then the nearest, as there may not be room for all. None
    /// while the camera moves to a new target.
    std::vector<sim::Neighbour> seen(const std::optional<std::string>& target) const;

    /// Those within the distance asked for of the camera, in any direction, the followed one too but not the
    /// user's own, the nearest first. Those on stand come after the others, so of more than `most` they are
    /// the first left out.
    std::vector<sim::Nearby> around(std::size_t most) const;

    /// Where `callsign` is in its flight, however far away it is, as long as it is listed.
    std::optional<Phase> phaseOf(std::string_view callsign) const;

    /// Forget them, but keep looking: object ids belong to one MSFS connection.
    void forget();

  private:
    struct Aircraft {
        std::string callsign;
        rig::GeoPoint position;
        double headingDeg;
        rig::Airframe airframe;
        Clock::time_point at;
        double rangeM = 0;
        // Where it was when it last moved `kActiveM`, or was first listed, and when it last did.
        std::optional<rig::GeoPoint> movedFrom;
        std::optional<Clock::time_point> movedAt;
        // Where it was when its speed was last worked out, and when; and whether it was flying.
        std::optional<rig::GeoPoint> timedFrom;
        Clock::time_point timedAt;
        bool flying = false;
        // Too fast on the ground to be taxiing; and whether it was in the air since it last wasn't.
        bool fast = false;
        bool landing = false;
        // Its height when its climb was last worked out, and when; and whether it is on approach.
        std::optional<double> climbFromM;
        Clock::time_point climbAt;
        bool approaching = false;
        std::optional<double> aboveGroundM;
        // Where its middle was in the last frame, and how fast it moves, in metres a second.
        std::optional<rig::GeoPoint> middle;
        rig::Enu velocity{};
        // Where it is in the view `NeighbourTuning::leadSeconds` after that.
        std::optional<rig::Nudge> seenAt;
    };

    void put(Aircraft& a, rig::GeoPoint position, double headingDeg);
    bool wanted() const { return wantSeen_ || aroundM_; }
    // Within `kOwnWithinM` of the user's aircraft.
    bool own(const Aircraft& a) const;
    bool active(const Aircraft& a) const;
    std::optional<Phase> phase(const Aircraft& a) const;
    static double nearM(const Aircraft& a) { return a.flying ? kNearFlyingM : kNearM; }

    NeighbourTuning tuning_;
    bool wantSeen_ = false;
    std::optional<double> aroundM_;
    std::map<std::uint32_t, Aircraft> aircraft_;
    std::optional<Clock::time_point> scannedAt_, framedAt_;
    std::optional<rig::GeoPoint> camera_, user_;
    std::optional<double> targetM_;
    double zoom_ = 1;
    bool settled_ = false;
    Clock::time_point now_{};
};

}  // namespace spyglass::sim
