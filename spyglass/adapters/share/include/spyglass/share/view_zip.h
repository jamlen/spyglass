#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <variant>

#include "spyglass/protocol/messages.h"

/// Saved views as a zip file that users share, such as on flightsim.to (ADR 0020). A shared file comes from
/// a stranger: it is read in memory, never unpacked to disk, and checked before anything uses it.
namespace spyglass::share {

/// The file in the zip that holds the views, in the format of the app's own.
inline constexpr const char* kViewsFile = "positions.json";

/// The most a zip's `kViewsFile`s may hold together, unpacked: some 10,000 views.
inline constexpr std::size_t kMaxUnpacked = 2 * 1024 * 1024;

/// Why a file couldn't be read or written.
struct ShareError {
    /// What to show the user, starting with its log id. Nothing in it comes from inside the file.
    std::string message;
};

/// The views in the zip file at `path`: those of every `kViewsFile` in it, in any folder, together. Other
/// files in it are left alone. Also takes a `.json` file by itself, as Safari unpacks what it downloads.
std::variant<protocol::SavedViews, ShareError> read(const std::filesystem::path& path);

/// Writes `views` to a new zip file at `path`, with `readme` as its README.txt.
std::optional<ShareError> write(const std::filesystem::path& path, const protocol::SavedViews& views,
                                const std::string& readme);

}  // namespace spyglass::share
