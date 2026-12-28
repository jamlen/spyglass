#include "spyglass/store/setting_file.h"

#include <fstream>

namespace spyglass::store {

std::optional<std::string> SettingFile::load() const {
    std::ifstream in(path_);
    std::string word;
    if (!(in >> word)) return std::nullopt;
    return word;
}

std::optional<StoreError> SettingFile::save(const std::string& word) const {
    std::error_code ec;
    std::filesystem::create_directories(path_.parent_path(), ec);
    if (ec)
        return StoreError{"[STORE-DIR] can't create " + path_.parent_path().string() + ": " + ec.message()};
    std::ofstream out(path_, std::ios::trunc);
    out << word << '\n';
    if (!out.flush()) return StoreError{"[STORE-WRITE] can't write " + path_.string()};
    return std::nullopt;
}

}  // namespace spyglass::store
