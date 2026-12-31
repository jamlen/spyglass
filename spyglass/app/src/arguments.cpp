#include "spyglass/app/arguments.h"

#include "spyglass/console/parse.h"
#include "spyglass/link/link.h"

namespace spyglass::app {

namespace {

constexpr std::string_view kUsage = "spyglass [--window | --help | --version]";

}  // namespace

Invocation parseArguments(std::span<const std::string_view> args) {
    if (args.empty()) return RunConsole{};
    if (args.size() > 1) return BadArguments{"give one option: " + std::string(kUsage)};
    const std::string_view arg = args.front();
    if (arg == "--help" || arg == "-h" || arg == "/?") return ShowHelp{};
    if (arg == "--window") return RunWindow{};
    if (arg == "--version") return ShowVersion{};
    return BadArguments{"unknown option '" + std::string(arg) + "': " + std::string(kUsage)};
}

std::string helpText() {
    return "Spyglass for MSFS and X-Plane: points the sim's camera at the aircraft you choose.\n\n"
           "usage: " +
           std::string(kUsage) +
           "\n\n"
           "--window opens Spyglass's window, now and each time it starts, as `ui on` does.\n\n"
           "Run it without options, then type these commands:\n" +
           console::helpText();
}

std::string versionText() {
    return std::string("Spyglass ") + SPYGLASS_VERSION + ", X-Plane link protocol " +
           std::to_string(link::kVersion);
}

}  // namespace spyglass::app
