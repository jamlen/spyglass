#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <variant>

#include "spyglass/protocol/messages.h"

/// What the app keeps between runs: the last view held at each place, so a run's first acquire near
/// one starts there.
namespace spyglass::store {

/// No views were saved yet: the first run.
struct NoSavedView {};

/// Saved views that couldn't be read or written.
struct StoreError {
    /// What was wrong, starting with its log id.
    std::string detail;
};

/// The saved views, none, or why they couldn't be read.
using Loaded = std::variant<NoSavedView, protocol::SavedViews, StoreError>;

/// The saved views in one JSON file, checked against the saved-views schema when read.
class ViewFile {
  public:
    explicit ViewFile(std::filesystem::path path) : path_(std::move(path)) {}

    /// The views saved last.
    Loaded load() const;

    /// Replaces the saved views, creating the folder if needed. The file is written beside it and
    /// renamed over it, so an app crash mid-write leaves the previous views, not half of them.
    std::optional<StoreError> save(const protocol::SavedViews& saved) const;

  private:
    std::filesystem::path path_;
};

}  // namespace spyglass::store
