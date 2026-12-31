#pragma once

#include <string>
#include <variant>

/// Starting the Spyglass app from EuroScope (ADR 0013 rule 9). Free of the EuroScope SDK.
namespace spyglass::euroscope {

/// The app was started.
struct Started {};

/// The installer hasn't put Spyglass on this PC, so where it is isn't known.
struct NotInstalled {};

/// Windows couldn't start the app at `path`, with its error code.
struct StartFailed {
    std::string path;
    unsigned long error;
};

using StartResult = std::variant<Started, NotInstalled, StartFailed>;

/// Starts the installed spyglass.exe in its own window, minimised and without taking the focus. It
/// closes once every EuroScope has.
StartResult startInstalledApp();

}  // namespace spyglass::euroscope
