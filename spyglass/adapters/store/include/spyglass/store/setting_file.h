#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <utility>

#include "spyglass/store/view_file.h"

namespace spyglass::store {

/// One setting kept between runs, a word in a file of its own.
class SettingFile {
  public:
    explicit SettingFile(std::filesystem::path path) : path_(std::move(path)) {}

    /// The word saved last, or nothing if there is none.
    std::optional<std::string> load() const;

    /// Replaces the word, creating the folder if needed.
    std::optional<StoreError> save(const std::string& word) const;

  private:
    std::filesystem::path path_;
};

}  // namespace spyglass::store
