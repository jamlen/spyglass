// A setting kept between runs (ADR 0015 rule 14).
#include <doctest/doctest.h>

#include <filesystem>
#include <random>

#include "spyglass/store/setting_file.h"

using namespace spyglass;
namespace fs = std::filesystem;

TEST_CASE("a setting saved loads back, in a folder made for it, and none is nothing") {
    const fs::path dir =
        fs::temp_directory_path() / ("spyglass-setting-" + std::to_string(std::random_device{}()));
    const store::SettingFile file(dir / "label-style.txt");
    CHECK_FALSE(file.load().has_value());
    CHECK_FALSE(file.save("radar").has_value());
    CHECK(file.load() == "radar");
    CHECK_FALSE(file.save("card all night").has_value());
    CHECK(file.load() == "card all night");
    // A folder where the file should be can't be written.
    CHECK(store::SettingFile(dir).save("radar")->detail.starts_with("[STORE-WRITE]"));
    fs::remove_all(dir);
}
