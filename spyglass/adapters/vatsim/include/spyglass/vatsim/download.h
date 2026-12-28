#pragma once

#include <memory>
#include <optional>
#include <string>
#include <variant>

#include "spyglass/vatsim/plans.h"

namespace spyglass::vatsim {

/// Downloads VATSIM's data feed on a thread of its own, so the camera never waits for it. Windows only. The
/// request names no aircraft or user.
class Download {
  public:
    Download();

    /// Starts a download, unless one is running.
    void start();

    /// The body, or why there is none: once for each download, after it ends.
    std::optional<std::variant<std::string, Failure>> finished();

  private:
    struct Shared;
    // Shared with the thread, which may outlive this at exit.
    std::shared_ptr<Shared> shared_;
};

}  // namespace spyglass::vatsim
