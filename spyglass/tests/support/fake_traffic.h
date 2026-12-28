#pragma once

#include <map>
#include <optional>
#include <string>

#include "spyglass/rig/traffic.h"

namespace spyglass::testing {

/// A sim's aircraft, placed by the test.
class FakeTraffic final : public rig::Traffic {
  public:
    std::map<std::string, rig::GeoPoint> aircraft;
    std::map<std::string, rig::Airframe> airframes;

    /// Puts `callsign` `offset` metres from `origin`.
    void place(const std::string& callsign, rig::GeoPoint origin, rig::Enu offset) {
        aircraft[callsign] = rig::fromEnu(origin, offset);
    }

    std::optional<rig::GeoPoint> position(const rig::Callsign& callsign) override {
        auto it = aircraft.find(callsign.value());
        if (it == aircraft.end()) return std::nullopt;
        return it->second;
    }

    rig::Airframe airframe(const rig::Callsign& callsign) override {
        auto it = airframes.find(callsign.value());
        if (it == airframes.end()) return {};
        return it->second;
    }
};

}  // namespace spyglass::testing
