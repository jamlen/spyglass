#include "spyglass/store/setting_file.h"

#include <fstream>

namespace spyglass::store {

std::optional<std::string> SettingFile::load() const {
    std::ifstream in(path_);
    std::string line;
    if (!std::getline(in >> std::ws, line)) return std::nullopt;
    return line;
}

std::optional<StoreError> SettingFile::save(const std::string& line) const {
    std::error_code ec;
    std::filesystem::create_directories(path_.parent_path(), ec);
    if (ec)
        return StoreError{"[STORE-DIR] can't create " + path_.parent_path().string() + ": " + ec.message()};
    std::ofstream out(path_, std::ios::trunc);
    out << line << '\n';
    if (!out.flush()) return StoreError{"[STORE-WRITE] can't write " + path_.string()};
    return std::nullopt;
}

}  // namespace spyglass::store
