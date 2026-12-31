#include "spyglass/trackaudio/message.h"

#include <cstdint>
#include <nlohmann/json.hpp>

namespace spyglass::trackaudio {

std::variant<session::Transmission, Ignored, Bad> parse(std::string_view text) {
    using nlohmann::json;
    const json message = json::parse(text, nullptr, false);
    if (!message.is_object()) return Bad{"not a JSON object"};
    const auto type = message.find("type");
    if (type == message.end() || !type->is_string()) return Bad{"no type"};
    const bool began = *type == "kRxBegin";
    if (!began && *type != "kRxEnd") return Ignored{};
    const auto value = message.find("value");
    if (value == message.end() || !value->is_object()) return Bad{"a transmission without a value"};
    const auto callsign = value->find("callsign");
    const auto frequency = value->find("pFrequencyHz");
    if (callsign == value->end() || !callsign->is_string()) return Bad{"a transmission without a callsign"};
    if (frequency == value->end() || !frequency->is_number_integer())
        return Bad{"a transmission without a frequency"};
    // Controllers and ATIS have an underscore (EGLL_TWR), which no aircraft's callsign may.
    const auto aircraft = rig::Callsign::parse(callsign->get_ref<const std::string&>());
    if (!aircraft) return Ignored{};
    return session::Transmission{*aircraft, frequency->get<std::int64_t>(), began};
}

}  // namespace spyglass::trackaudio
