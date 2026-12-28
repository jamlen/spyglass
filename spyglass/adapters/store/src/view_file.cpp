#include "spyglass/store/view_file.h"

#include <fstream>
#include <sstream>

#include "spyglass/link/link.h"

namespace spyglass::store {

Loaded ViewFile::load() const {
    std::error_code ec;
    if (!std::filesystem::exists(path_, ec) && !ec) return NoSavedView{};
    std::ifstream in(path_);
    if (!in) return StoreError{"[STORE-READ] can't open " + path_.string()};
    std::stringstream text;
    text << in.rdbuf();
    auto parsed = link::parseSavedViews(text.str());
    if (auto* saved = std::get_if<protocol::SavedViews>(&parsed)) return *saved;
    const auto& e = std::get<link::LinkError>(parsed);
    return StoreError{std::string(link::errorId(e.error)) + " " + path_.string() + ": " + e.detail};
}

std::optional<StoreError> ViewFile::save(const protocol::SavedViews& saved) const {
    std::error_code ec;
    std::filesystem::create_directories(path_.parent_path(), ec);
    if (ec)
        return StoreError{"[STORE-DIR] can't create " + path_.parent_path().string() + ": " + ec.message()};
    std::filesystem::path temp = path_;
    temp += ".new";
    {
        std::ofstream out(temp, std::ios::trunc);
        out << link::encode(saved);
        if (!out.flush()) return StoreError{"[STORE-WRITE] can't write " + temp.string()};
    }
    std::filesystem::rename(temp, path_, ec);
    if (ec) return StoreError{"[STORE-RENAME] can't replace " + path_.string() + ": " + ec.message()};
    return std::nullopt;
}

}  // namespace spyglass::store
