// Zip files of views from strangers: what is wrong with one is said, and nothing in it does harm.
#include <doctest/doctest.h>
#include <miniz.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <utility>
#include <vector>

#include "spyglass/share/view_zip.h"

using namespace spyglass;
namespace fs = std::filesystem;

namespace {

const std::string kViews =
    R"({"airports":[{"icao":"EGLL","views":[{"name":"tower","view":{"latDeg":51.5,"lonDeg":-0.5,)"
    R"("altM":115,"headingDeg":90,"pitchDeg":-3,"zoom":2}}]}],"cinematic":false})";

struct TempDir {
    fs::path path;
    TempDir()
        : path(fs::temp_directory_path() / ("spyglass-share-" + std::to_string(std::random_device{}()))) {
        fs::create_directories(path);
    }
    ~TempDir() { fs::remove_all(path); }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

void put(const fs::path& path, const std::string& bytes) { std::ofstream(path, std::ios::binary) << bytes; }

std::string zipOf(const std::vector<std::pair<std::string, std::string>>& files) {
    mz_zip_archive zip{};
    REQUIRE(mz_zip_writer_init_heap(&zip, 0, 0));
    for (const auto& [name, text] : files)
        REQUIRE(mz_zip_writer_add_mem(&zip, name.c_str(), text.data(), text.size(),
                                      static_cast<mz_uint>(MZ_BEST_COMPRESSION)));
    void* data = nullptr;
    std::size_t size = 0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&zip, &data, &size));
    std::string bytes(static_cast<const char*>(data), size);
    mz_free(data);
    mz_zip_writer_end(&zip);
    return bytes;
}

using Read = std::variant<protocol::SavedViews, share::ShareError>;

Read readBytes(const std::string& bytes, const char* name = "views.zip") {
    TempDir dir;
    put(dir.path / name, bytes);
    return share::read(dir.path / name);
}

std::string errorOf(const Read& read) {
    const auto* error = std::get_if<share::ShareError>(&read);
    return error ? error->message : "no error";
}

std::size_t airportsIn(const Read& read) {
    CAPTURE(errorOf(read));
    REQUIRE(std::holds_alternative<protocol::SavedViews>(read));
    return std::get<protocol::SavedViews>(read).airports.size();
}

}  // namespace

TEST_CASE("views written to a zip read back, without a readme in the way") {
    TempDir dir;
    const auto path = dir.path / fs::path(u8"Jos\u00e9 views.zip");
    const auto views = std::get<protocol::SavedViews>(readBytes(zipOf({{"positions.json", kViews}})));
    REQUIRE_FALSE(share::write(path, views, "how to use it").has_value());
    const auto back = share::read(path);
    REQUIRE(airportsIn(back) == 1);
    CHECK(std::get<protocol::SavedViews>(back).airports[0].views[0].view.latDeg == 51.5);
}

TEST_CASE("views are found in any folder of the zip, and several files are taken together") {
    CHECK(airportsIn(readBytes(zipOf({{"readme.txt", "hi"},
                                      {"My views/Positions.JSON", kViews},
                                      {"__MACOSX/My views/._positions.json", "junk"},
                                      {"more\\positions.json", kViews}}))) == 2);
}

TEST_CASE("the sender's settings are left behind") {
    CHECK_FALSE(
        std::get<protocol::SavedViews>(readBytes(zipOf({{"positions.json", kViews}}))).cinematic.has_value());
    CHECK_FALSE(std::get<protocol::SavedViews>(readBytes(kViews, "positions.json")).cinematic.has_value());
}

TEST_CASE("a json file by itself reads, also with a byte order mark") {
    CHECK(airportsIn(readBytes(kViews, "positions.json")) == 1);
    CHECK(airportsIn(readBytes("\xEF\xBB\xBF" + kViews, "positions.JSON")) == 1);
}

TEST_CASE("a name that climbs out of its folder reads, and writes nothing") {
    TempDir dir;
    put(dir.path / "views.zip", zipOf({{"../../positions.json", kViews}, {"../evil.txt", "x"}}));
    CHECK(airportsIn(share::read(dir.path / "views.zip")) == 1);
    CHECK(std::distance(fs::directory_iterator(dir.path), fs::directory_iterator{}) == 1);
}

TEST_CASE("what isn't a zip of views says so") {
    CHECK(errorOf(readBytes("not a zip")).starts_with("[SHARE-ZIP]"));
    CHECK(errorOf(readBytes("")).starts_with("[SHARE-ZIP]"));
    CHECK(errorOf(readBytes(zipOf({{"scenery.bgl", "x"}}))).starts_with("[SHARE-NONE]"));
    CHECK(errorOf(readBytes(zipOf({{"positions.json", "{"}}))).starts_with("[SHARE-VIEWS]"));
    CHECK(errorOf(readBytes(zipOf({{"positions.json", R"({"airports":[{"icao":"x"}]})"}})))
              .starts_with("[SHARE-VIEWS]"));
}

TEST_CASE("nothing from inside a bad file is shown") {
    const auto error = errorOf(readBytes(zipOf({{"positions.json", "\x1b]0;evil\x07"}})));
    CHECK(error.starts_with("[SHARE-VIEWS]"));
    CHECK(error.find("evil") == std::string::npos);
}

TEST_CASE("a file that unpacks to too much is refused") {
    const std::string big(share::kMaxUnpacked + 1, ' ');
    CHECK(errorOf(readBytes(zipOf({{"positions.json", big}}))).starts_with("[SHARE-SIZE]"));
    CHECK(errorOf(readBytes(big, "positions.json")).starts_with("[SHARE-SIZE]"));
    // Each small enough, but not together.
    const std::string half = kViews + std::string(share::kMaxUnpacked / 2, ' ');
    CHECK(errorOf(readBytes(zipOf({{"a/positions.json", half}, {"b/positions.json", half}})))
              .starts_with("[SHARE-SIZE]"));
}

TEST_CASE("a file that unpacks to more than the zip says is damaged") {
    std::string bytes = zipOf({{"positions.json", std::string(200000, ' ')}});
    // The unpacked size in the central directory, 24 bytes into its entry.
    const auto entry = bytes.rfind("PK\x01\x02");
    REQUIRE(entry != std::string::npos);
    bytes[entry + 24] = 16;
    bytes[entry + 25] = bytes[entry + 26] = bytes[entry + 27] = 0;
    CHECK(errorOf(readBytes(bytes)).starts_with("[SHARE-"));
}

TEST_CASE("a folder or no file at all is an error") {
    TempDir dir;
    CHECK(errorOf(share::read(dir.path)).starts_with("[SHARE-FOLDER]"));
    CHECK(errorOf(share::read(dir.path / "gone.zip")).starts_with("[SHARE-READ]"));
}

TEST_CASE("a zip cut short or with any byte changed never does more than fail") {
    const std::string good = zipOf({{"a/readme.txt", "hello"}, {"positions.json", kViews}});
    for (std::size_t i = 0; i < good.size(); ++i) {
        CAPTURE(i);
        CHECK_NOTHROW(readBytes(good.substr(0, i)));
        for (const int flip : {0x01, 0x80, 0xFF}) {
            std::string bad = good;
            bad[i] = static_cast<char>(bad[i] ^ flip);
            CHECK_NOTHROW(readBytes(bad));
        }
    }
}
