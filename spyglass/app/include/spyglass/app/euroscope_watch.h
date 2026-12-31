#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>

namespace spyglass::app {

/// Tells when to close a Spyglass that EuroScope started: once every EuroScope it knows of has ended (ADR
/// 0013 rule 9). It goes by the processes, not by the link going quiet, as EuroScope can hold its thread for
/// seconds, and can crash without a goodbye.
class EuroScopeWatch {
  public:
    /// Whether a process has ended.
    using Ended = std::function<bool()>;
    /// Starts watching the process with this id. It is called once for each.
    using Open = std::function<Ended(std::uint32_t process)>;

    /// `startedBy` is the EuroScope that started Spyglass, or nothing when the user did: Spyglass then stays
    /// open, and nothing is watched.
    EuroScopeWatch(std::optional<std::uint32_t> startedBy, Open open);

    /// The plugin in the EuroScope with this process id was heard.
    void heard(std::uint32_t process);

    /// Whether to close Spyglass now.
    bool allClosed() const;

  private:
    Open open_;
    // Empty when the user started Spyglass.
    std::map<std::uint32_t, Ended> euroScopes_;
};

}  // namespace spyglass::app
