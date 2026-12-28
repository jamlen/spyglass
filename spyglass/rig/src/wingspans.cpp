#include "spyglass/rig/wingspans.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>

namespace spyglass::rig {

namespace {

// Manufacturers' figures, to the decimetre; with winglets or sharklets where most of the type has
// them. Framing tolerates a few per cent, so variants share their family's span.
constexpr std::pair<std::string_view, double> kSpans[] = {
    // Airbus
    {"A124", 73.3},
    {"A19N", 35.8},
    {"A20N", 35.8},
    {"A21N", 35.8},
    {"A225", 88.4},
    {"A306", 44.8},
    {"A30B", 44.8},
    {"A310", 43.9},
    {"A318", 34.1},
    {"A319", 35.8},
    {"A320", 35.8},
    {"A321", 35.8},
    {"A332", 60.3},
    {"A333", 60.3},
    {"A337", 60.3},
    {"A338", 64.0},
    {"A339", 64.0},
    {"A342", 60.3},
    {"A343", 60.3},
    {"A345", 63.5},
    {"A346", 63.5},
    {"A359", 64.8},
    {"A35K", 64.8},
    {"A388", 79.8},
    {"A400", 42.4},
    {"BCS1", 35.1},
    {"BCS3", 35.1},
    // Boeing and McDonnell Douglas
    {"B703", 44.4},
    {"B712", 28.4},
    {"B721", 32.9},
    {"B722", 32.9},
    {"B732", 28.4},
    {"B733", 28.9},
    {"B734", 28.9},
    {"B735", 28.9},
    {"B736", 35.8},
    {"B737", 35.8},
    {"B738", 35.8},
    {"B739", 35.8},
    {"B37M", 35.9},
    {"B38M", 35.9},
    {"B39M", 35.9},
    {"B3XM", 35.9},
    {"B741", 59.6},
    {"B742", 59.6},
    {"B743", 59.6},
    {"B744", 64.4},
    {"B748", 68.4},
    {"B74S", 59.6},
    {"B752", 38.1},
    {"B753", 38.1},
    {"B762", 47.6},
    {"B763", 47.6},
    {"B764", 51.9},
    {"B772", 60.9},
    {"B77L", 64.8},
    {"B77W", 64.8},
    {"B778", 71.8},
    {"B779", 71.8},
    {"B788", 60.1},
    {"B789", 60.1},
    {"B78X", 60.1},
    {"C17", 51.8},
    {"DC10", 50.4},
    {"DC3", 29.0},
    {"DC87", 45.2},
    {"K35R", 39.9},
    {"MD11", 51.7},
    {"MD81", 32.9},
    {"MD82", 32.9},
    {"MD83", 32.9},
    {"MD87", 32.9},
    {"MD88", 32.9},
    {"MD90", 32.9},
    // Other airliners and freighters
    {"AN12", 38.0},
    {"AT43", 24.6},
    {"AT45", 24.6},
    {"AT46", 24.6},
    {"AT72", 27.1},
    {"AT75", 27.1},
    {"AT76", 27.1},
    {"B461", 26.3},
    {"B462", 26.3},
    {"B463", 26.3},
    {"C130", 40.4},
    {"CONC", 25.6},
    {"CRJ1", 21.2},
    {"CRJ2", 21.2},
    {"CRJ7", 23.2},
    {"CRJ9", 24.9},
    {"CRJX", 26.2},
    {"D328", 21.0},
    {"DH8A", 25.9},
    {"DH8B", 25.9},
    {"DH8C", 27.4},
    {"DH8D", 28.4},
    {"E135", 20.0},
    {"E145", 20.0},
    {"E170", 26.0},
    {"E175", 26.0},
    {"E190", 28.7},
    {"E195", 28.7},
    {"E290", 33.7},
    {"E295", 35.1},
    {"E75L", 26.0},
    {"E75S", 26.0},
    {"F100", 28.1},
    {"F70", 28.1},
    {"IL76", 50.5},
    {"J328", 21.0},
    {"JS41", 18.3},
    {"L101", 47.3},
    {"RJ1H", 26.3},
    {"RJ85", 26.3},
    {"SB20", 24.8},
    {"SF34", 21.4},
    {"SU95", 27.8},
    {"T154", 37.6},
    // Business aircraft
    {"B350", 17.7},
    {"BE20", 16.6},
    {"C25A", 15.5},
    {"C25B", 15.5},
    {"C525", 14.4},
    {"C56X", 17.2},
    {"C680", 19.4},
    {"C68A", 22.0},
    {"C700", 22.0},
    {"CL30", 19.5},
    {"CL35", 21.0},
    {"CL60", 19.6},
    {"E50P", 12.3},
    {"E55P", 16.2},
    {"F2TH", 21.4},
    {"F900", 19.3},
    {"FA7X", 26.2},
    {"FA8X", 26.3},
    {"G280", 19.2},
    {"GL5T", 28.7},
    {"GL7T", 31.7},
    {"GLEX", 28.7},
    {"GLF4", 23.7},
    {"GLF5", 28.5},
    {"GLF6", 30.4},
    {"H25B", 15.7},
    {"LJ45", 14.6},
    {"LJ75", 15.5},
    {"PC12", 16.3},
    {"PC24", 17.0},
    {"TBM7", 12.8},
    {"TBM8", 12.8},
    {"TBM9", 12.8},
    // Light aircraft
    {"BE36", 10.2},
    {"BE58", 11.5},
    {"C150", 10.2},
    {"C152", 10.2},
    {"C172", 11.0},
    {"C182", 11.0},
    {"C206", 11.0},
    {"C208", 15.9},
    {"C210", 11.2},
    {"DA40", 11.9},
    {"DA42", 13.4},
    {"DA62", 14.6},
    {"DHC2", 14.6},
    {"DHC6", 19.8},
    {"P28A", 10.7},
    {"P28R", 10.8},
    {"PA32", 11.0},
    {"PA34", 11.9},
    {"PA44", 11.8},
    {"PA46", 13.1},
    {"SR20", 11.7},
    {"SR22", 11.7},
};

}  // namespace

std::optional<std::string> icaoTypeDesignator(std::string_view text) {
    std::string type;
    for (const char c : text) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u)) type.push_back(static_cast<char>(std::toupper(u)));
    }
    if (type.size() < 2 || type.size() > 4) return std::nullopt;
    return type;
}

std::optional<double> wingspanOfType(std::string_view icaoType) {
    std::string upper(icaoType);
    std::ranges::transform(upper, upper.begin(), [](char c) {
        return static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    });
    const auto it =
        std::ranges::find(kSpans, std::string_view(upper), &std::pair<std::string_view, double>::first);
    if (it == std::ranges::end(kSpans)) return std::nullopt;
    return it->second;
}

}  // namespace spyglass::rig
