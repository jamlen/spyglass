#include "spyglass/share/view_zip.h"

#include <miniz.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>
#include <utility>

#include "spyglass/link/link.h"

namespace spyglass::share {

namespace {

constexpr const char* kNotAZip = "[SHARE-ZIP] that isn't a zip file Spyglass can read";
constexpr const char* kDamaged = "[SHARE-DAMAGED] the zip file is damaged: download it again";
constexpr const char* kLocked =
    "[SHARE-LOCKED] the views in the zip file have a password or an unusual format";
constexpr const char* kTooLarge = "[SHARE-SIZE] the file holds too much to be Spyglass views";
constexpr const char* kCantOpen = "[SHARE-READ] can't open that file";

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

// The last part of a name in a zip. Some zips made on Windows have backslashes.
std::string baseName(std::string_view name) {
    const auto slash = name.find_last_of("/\\");
    return lower(slash == std::string_view::npos ? name : name.substr(slash + 1));
}

std::variant<protocol::SavedViews, ShareError> parse(std::string_view text) {
    // Notepad may have put a byte order mark in front.
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    auto parsed = link::parseSavedViews(text);
    if (auto* views = std::get_if<protocol::SavedViews>(&parsed)) return std::move(*views);
    // Its detail quotes the file, which could hold anything, so it isn't shown.
    const auto& e = std::get<link::LinkError>(parsed);
    return ShareError{
        std::string("[SHARE-VIEWS] ") + kViewsFile + " isn't valid: its " +
        (e.error == link::ParseError::NotJson ? "text isn't JSON" : "contents aren't Spyglass views")};
}

std::size_t readAt(void* stream, mz_uint64 offset, void* to, std::size_t size) {
    auto& in = *static_cast<std::ifstream*>(stream);
    in.clear();
    if (!in.seekg(static_cast<std::streamoff>(offset))) return 0;
    in.read(static_cast<char*>(to), static_cast<std::streamsize>(size));
    return static_cast<std::size_t>(in.gcount());
}

// Ends the archive on every way out.
struct Reader {
    mz_zip_archive zip{};
    ~Reader() { mz_zip_reader_end(&zip); }
};
struct Writer {
    mz_zip_archive zip{};
    ~Writer() { mz_zip_writer_end(&zip); }
};

std::variant<protocol::SavedViews, ShareError> readZip(std::ifstream& in, std::uintmax_t size) {
    Reader reader;
    mz_zip_archive& zip = reader.zip;
    zip.m_pRead = readAt;
    zip.m_pIO_opaque = &in;
    if (!mz_zip_reader_init(&zip, size, 0)) return ShareError{kNotAZip};

    protocol::SavedViews all;
    std::size_t unpacked = 0;
    bool found = false;
    for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); ++i) {
        mz_zip_archive_file_stat entry;
        if (!mz_zip_reader_file_stat(&zip, i, &entry)) return ShareError{kDamaged};
        if (entry.m_is_directory || baseName(entry.m_filename) != kViewsFile) continue;
        found = true;
        if (!entry.m_is_supported || entry.m_is_encrypted) return ShareError{kLocked};
        // The size the zip gives. Unpacking stops at the buffer's end if there is more than that.
        if (entry.m_uncomp_size > kMaxUnpacked - unpacked) return ShareError{kTooLarge};
        std::string text(static_cast<std::size_t>(entry.m_uncomp_size), '\0');
        unpacked += text.size();
        if (!mz_zip_reader_extract_to_mem(&zip, i, text.data(), text.size(), 0)) return ShareError{kDamaged};
        auto parsed = parse(text);
        if (auto* error = std::get_if<ShareError>(&parsed)) return std::move(*error);
        auto& airports = std::get<protocol::SavedViews>(parsed).airports;
        std::move(airports.begin(), airports.end(), std::back_inserter(all.airports));
    }
    if (!found)
        return ShareError{
            std::string("[SHARE-NONE] there are no Spyglass views in that zip file: it has no ") +
            kViewsFile};
    return all;
}

}  // namespace

std::variant<protocol::SavedViews, ShareError> read(const std::filesystem::path& path) {
    std::error_code ec;
    // Not a folder or a device, which could wait for ever.
    if (!std::filesystem::is_regular_file(path, ec)) {
        if (std::filesystem::is_directory(path, ec))
            return ShareError{"[SHARE-FOLDER] that is a folder: drop the zip file, or the " +
                              std::string(kViewsFile) + " in the folder"};
        return ShareError{kCantOpen};
    }
    const auto size = std::filesystem::file_size(path, ec);
    std::ifstream in(path, std::ios::binary);
    if (ec || !in) return ShareError{kCantOpen};
    // Not string(), which throws on Windows for letters outside its code page.
    const std::u8string extension = path.extension().u8string();
    if (lower(std::string(extension.begin(), extension.end())) != ".json") return readZip(in, size);

    if (size > kMaxUnpacked) return ShareError{kTooLarge};
    std::string text(static_cast<std::size_t>(size), '\0');
    if (!in.read(text.data(), static_cast<std::streamsize>(text.size()))) return ShareError{kCantOpen};
    auto parsed = parse(text);
    // As from a zip, only the views: the sender's settings aren't the reader's.
    if (auto* views = std::get_if<protocol::SavedViews>(&parsed))
        return protocol::SavedViews{std::move(views->airports), std::nullopt, std::nullopt, std::nullopt,
                                    std::nullopt};
    return parsed;
}

std::optional<ShareError> write(const std::filesystem::path& path, const protocol::SavedViews& views,
                                const std::string& readme) {
    const std::string text = link::encode(views);
    if (text.size() > kMaxUnpacked)
        return ShareError{"[SHARE-MANY] too many views for one zip file: export one airport at a time"};
    Writer writer;
    void* data = nullptr;
    std::size_t size = 0;
    const auto add = [&](const char* name, const std::string& contents) {
        return mz_zip_writer_add_mem(&writer.zip, name, contents.data(), contents.size(),
                                     static_cast<mz_uint>(MZ_DEFAULT_LEVEL));
    };
    if (!mz_zip_writer_init_heap(&writer.zip, 0, 0) || !add(kViewsFile, text) || !add("README.txt", readme) ||
        !mz_zip_writer_finalize_heap_archive(&writer.zip, &data, &size))
        return ShareError{"[SHARE-PACK] couldn't make the zip file"};
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    mz_free(data);
    if (!out.flush()) return ShareError{"[SHARE-WRITE] couldn't write the zip file"};
    return std::nullopt;
}

}  // namespace spyglass::share
