#pragma once

#include <spdlog/spdlog.h>

#include <memory>
#include <optional>
#include <vector>

#include "spyglass/label/label.h"
#include "spyglass/label/radar.h"
#include "spyglass/msfs/msfs_core.h"

/// The SimConnect adapter (ADR 0008 rule 4): MSFS's messages into the core, the core's calls and poses
/// out. Windows only; everything it decides is in `Core` and `Traffic`, tested on the host.
namespace spyglass::msfs {

/// How long to wait between attempts to connect while MSFS isn't running.
inline constexpr Clock::duration kConnectRetry = std::chrono::seconds(2);
/// How often MSFS is reported to the controller, and its camera read.
inline constexpr Clock::duration kReportEvery = std::chrono::milliseconds(100);

/// One SimConnect connection, opened when MSFS runs and reopened after it closes.
class SimConnectLink {
  public:
    explicit SimConnectLink(spdlog::logger& log);
    ~SimConnectLink();
    SimConnectLink(const SimConnectLink&) = delete;
    SimConnectLink& operator=(const SimConnectLink&) = delete;

    /// Connects if it is time to try, then handles every message waiting: a pose goes to the camera on
    /// each of MSFS's frames. Call it every couple of milliseconds.
    void poll(Clock::time_point now);

    /// Passes the controller's intent to the core, and makes the camera call it asks for.
    void send(const protocol::Intent& intent);

    /// The report for the controller, every `kReportEvery` and straight after an intent, while connected.
    std::optional<sim::Report> report(Clock::time_point now);

    /// Whether to report the other aircraft near the camera: those in view for `labels all`, and those in any
    /// direction for the Stream Deck.
    void wantNeighbours(bool seen, std::optional<double> aroundM);

    /// Whether there are labels to show, so that MSFS is asked to open the label panel.
    void wantPanel(bool wanted, Clock::time_point now);

    /// Whether the panel is closed but may still open, having just been asked for.
    bool panelOpening(Clock::time_point now) const;

    /// Has the label panel show `label`, or nothing, and `tags`, nearest first, dark for `night`. False when
    /// the panel isn't open in MSFS, so they aren't seen. Call it after `poll`.
    bool showLabels(const std::optional<label::Label>& label, const std::vector<label::Tag>& tags, bool night,
                    Clock::time_point now);

    /// As the other `showLabels`, with `radar`'s boxes instead, the aircraft followed first and then the
    /// nearest.
    bool showLabels(const std::vector<label::RadarTag>& radar, bool night, Clock::time_point now);

    /// Gives the camera back if held, and disconnects.
    void close();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace spyglass::msfs
