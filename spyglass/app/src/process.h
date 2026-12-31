#pragma once

#include <cstdint>
#include <functional>

namespace spdlog {
class logger;
}

namespace spyglass::app {

/// Watches the process with this id: the result says whether it has ended. One that can't be watched is
/// logged and never counts as ended.
std::function<bool()> watchProcess(std::uint32_t id, spdlog::logger& log);

}  // namespace spyglass::app
