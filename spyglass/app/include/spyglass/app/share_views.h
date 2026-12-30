#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "spyglass/app/controller.h"
#include "spyglass/console/parse.h"

/// Sharing saved views as zip files (ADR 0020), however the file is named: typed, dropped on the console, or
/// picked in some later front end.
namespace spyglass::app {

/// Adds the views in the file at `path` to `controller`'s. Returns what to show.
std::vector<std::string> importViews(Controller& controller, const std::filesystem::path& path);

/// Writes the views `wanted` names to a new zip file in `folder`, never over another. Returns what to show.
std::vector<std::string> exportViews(const Controller& controller, const console::ExportViews& wanted,
                                     const std::filesystem::path& folder);

/// Carries out a console command: `position import` and `position export` here, with zip files put in
/// `folder`, and the rest by `controller`. Returns what to show.
std::vector<std::string> carryOut(Controller& controller, const console::Command& command,
                                  Clock::time_point now, const std::filesystem::path& folder);

}  // namespace spyglass::app
