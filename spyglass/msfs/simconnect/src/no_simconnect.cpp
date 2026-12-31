// Off Windows there is no MSFS to reach: the link never connects, and Spyglass drives X-Plane only.
#include "spyglass/msfs/simconnect_link.h"

namespace spyglass::msfs {

struct SimConnectLink::Impl {};

SimConnectLink::SimConnectLink(spdlog::logger&) {}
SimConnectLink::~SimConnectLink() = default;
void SimConnectLink::poll(Clock::time_point) {}
void SimConnectLink::send(const protocol::Intent&) {}
std::optional<sim::Report> SimConnectLink::report(Clock::time_point) { return std::nullopt; }
void SimConnectLink::wantNeighbours(bool, std::optional<double>) {}
void SimConnectLink::wantPanel(bool, Clock::time_point) {}
bool SimConnectLink::panelOpening(Clock::time_point) const { return false; }
bool SimConnectLink::showLabels(const std::optional<label::Label>&, const std::vector<label::Tag>&, bool,
                                Clock::time_point) {
    return false;
}
bool SimConnectLink::showLabels(const std::vector<label::RadarTag>&, bool, Clock::time_point) {
    return false;
}
void SimConnectLink::close() {}

}  // namespace spyglass::msfs
