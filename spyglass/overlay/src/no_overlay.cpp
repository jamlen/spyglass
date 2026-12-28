// Off Windows there are no labels yet (ADR 0016 rule 2): the controller refuses `labels on`.
#include "spyglass/overlay/overlay.h"

namespace spyglass::overlay {

struct Overlay::Impl {};

Overlay::Overlay(spdlog::logger&, std::filesystem::path) {}
Overlay::~Overlay() = default;
void Overlay::show(const std::optional<label::Label>&, const std::vector<label::Tag>&, bool, sim::Sim,
                   Clock::time_point) {}
void Overlay::show(const std::vector<label::RadarTag>&, bool, sim::Sim, Clock::time_point) {}

}  // namespace spyglass::overlay
