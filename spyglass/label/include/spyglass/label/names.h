#pragma once

#include <optional>
#include <string>
#include <string_view>

/// Readable names for the codes in a flight plan, for the label (ADR 0015).
namespace spyglass::label {

/// An airport as the label shows it.
struct Airport {
    /// Its IATA code, or the ICAO one when it has none or isn't listed.
    std::string code;
    /// Its city, UTF-8; empty for an airport not listed.
    std::string city;

    bool operator==(const Airport&) const = default;
};

/// The airport of ICAO code `icao`.
Airport airportOf(std::string_view icao);

/// The three-letter ICAO designator that starts `callsign` ("THY1995": THY), upper case, or nothing for a
/// registration.
std::optional<std::string> airlineCodeOf(std::string_view callsign);

/// The name of the airline with this ICAO designator, in capitals, if it is known.
std::optional<std::string> airlineNamed(std::string_view code);

/// The airline whose three-letter ICAO designator starts `callsign` ("THY1995": Turkish Airlines), or
/// nothing for a registration or an airline not listed.
std::optional<std::string> airlineOf(std::string_view callsign);

}  // namespace spyglass::label
