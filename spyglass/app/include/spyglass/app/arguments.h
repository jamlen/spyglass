#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace spyglass::app {

/// No options: start the console.
struct RunConsole {};
/// `--window`: start the console and turn Spyglass's window on, as `ui on` does (ADR 0021).
struct RunWindow {};
/// `--euroscope=<process id>`, which the EuroScope plugin starts Spyglass with: start the console, and close
/// once every EuroScope has (ADR 0013 rule 9). `helpText()` leaves it out, as nobody types it.
struct RunForEuroScope {
    std::uint32_t process;
};
/// `--help`, `-h` or `/?`: print `helpText()` and exit.
struct ShowHelp {};
/// `--version`: print `versionText()` and exit.
struct ShowVersion {};
/// Anything else: print `message` and exit with an error.
struct BadArguments {
    /// What was wrong, and the usage line.
    std::string message;
};

/// What spyglass.exe was asked to do.
using Invocation = std::variant<RunConsole, RunWindow, RunForEuroScope, ShowHelp, ShowVersion, BadArguments>;

/// Reads the command line, without the program name.
Invocation parseArguments(std::span<const std::string_view> args);

/// What `--help` prints: the usage line and the console's commands.
std::string helpText();

/// What `--version` prints: this build's version and the link protocol it speaks (ADR 0011).
std::string versionText();

}  // namespace spyglass::app
