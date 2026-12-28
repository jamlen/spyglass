#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace spyglass::rig {

/// `text` as an ICAO type designator: its letters and digits, upper-cased, if there are 2 to 4.
std::optional<std::string> icaoTypeDesignator(std::string_view text);

/// The wingspan in metres of an aircraft of ICAO type designator `icaoType` (such as "A388"), whatever
/// the case, or nothing for a type not listed. Covers the airliners, regional, business and light
/// aircraft seen on VATSIM; helicopters are left out, as their rotor isn't a wingspan.
std::optional<double> wingspanOfType(std::string_view icaoType);

}  // namespace spyglass::rig
