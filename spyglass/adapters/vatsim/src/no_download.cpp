// Off Windows there is no label yet (ADR 0016 rule 2), so nothing asks for a flight plan.
#include "spyglass/vatsim/download.h"

namespace spyglass::vatsim {

struct Download::Shared {};

Download::Download() = default;
void Download::start() {}
std::optional<std::variant<std::string, Failure>> Download::finished() { return std::nullopt; }

}  // namespace spyglass::vatsim
