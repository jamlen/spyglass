// spyglass.exe's command line: --help and --version answer and exit; no option starts the console.
#include <doctest/doctest.h>

#include "spyglass/app/arguments.h"
#include "spyglass/console/parse.h"

using namespace spyglass;
using Args = std::vector<std::string_view>;

TEST_CASE("no arguments start the console") {
    CHECK(std::holds_alternative<app::RunConsole>(app::parseArguments(Args{})));
}

TEST_CASE("--help shows help") {
    CHECK(std::holds_alternative<app::ShowHelp>(app::parseArguments(Args{"--help"})));
}

TEST_CASE("-h shows help") { CHECK(std::holds_alternative<app::ShowHelp>(app::parseArguments(Args{"-h"}))); }

TEST_CASE("/? shows help") { CHECK(std::holds_alternative<app::ShowHelp>(app::parseArguments(Args{"/?"}))); }

TEST_CASE("--window opens the window") {
    CHECK(std::holds_alternative<app::RunWindow>(app::parseArguments(Args{"--window"})));
}

TEST_CASE("--euroscope names the EuroScope that started Spyglass") {
    CHECK(std::get<app::RunForEuroScope>(app::parseArguments(Args{"--euroscope=4242"})).process == 4242);
    for (const auto* bad : {"--euroscope", "--euroscope=", "--euroscope=0", "--euroscope=-1",
                            "--euroscope=12x", "--euroscope=99999999999"}) {
        CAPTURE(bad);
        CHECK(std::holds_alternative<app::BadArguments>(app::parseArguments(Args{bad})));
    }
}

TEST_CASE("--version shows the version") {
    CHECK(std::holds_alternative<app::ShowVersion>(app::parseArguments(Args{"--version"})));
}

TEST_CASE("an unknown option says what to type instead") {
    const auto parsed = app::parseArguments(Args{"--bogus"});
    CHECK(std::get<app::BadArguments>(parsed).message ==
          "unknown option '--bogus': spyglass [--window | --help | --version]");
}

TEST_CASE("more than one option is refused") {
    const auto parsed = app::parseArguments(Args{"--help", "--version"});
    CHECK(std::get<app::BadArguments>(parsed).message ==
          "give one option: spyglass [--window | --help | --version]");
}

TEST_CASE("help shows the usage line") {
    CHECK(app::helpText().find("usage: spyglass [--window | --help | --version]") != std::string::npos);
}

TEST_CASE("help lists the console commands") {
    CHECK(app::helpText().find(console::helpText()) != std::string::npos);
}

TEST_CASE("the version names the build and the link protocol") {
    CHECK(app::versionText() == std::string("Spyglass ") + SPYGLASS_VERSION + ", X-Plane link protocol 2");
}
