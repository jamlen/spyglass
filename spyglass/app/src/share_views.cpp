#include "spyglass/app/share_views.h"

#include <optional>
#include <string_view>
#include <system_error>
#include <variant>

#include "spyglass/share/view_zip.h"

namespace spyglass::app {

namespace {

// Paths are UTF-8 in the console, whatever Windows' own code page.
std::filesystem::path fromUtf8(const std::string& path) {
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

std::string toUtf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

// A path in `folder` no file has: `<name>.zip`, else `<name>-2.zip` and so on. Nothing after 1000.
std::optional<std::filesystem::path> unusedZip(const std::filesystem::path& folder, const std::string& name) {
    for (int n = 1; n <= 1000; ++n) {
        const auto path = folder / (name + (n == 1 ? "" : "-" + std::to_string(n)) + ".zip");
        std::error_code ec;
        if (!std::filesystem::exists(path, ec) && !ec) return path;
    }
    return std::nullopt;
}

// Windows line ends, for Notepad on any Windows.
std::string readme(const protocol::SavedViews& views) {
    std::string text =
        "Camera views for Spyglass\r\n"
        "=========================\r\n\r\n"
        "Spyglass points the sim's camera at the aircraft you select in EuroScope.\r\n"
        "https://simspyglass.app\r\n\r\n"
        "To add these views to yours:\r\n\r\n"
        "1. Start Spyglass. It must be newer than version 0.2.1.\r\n"
        "2. Drop this zip file on Spyglass's window, as it is, and press Enter.\r\n"
        "3. Type position load, then an airport and a view from this list:\r\n\r\n";
    for (const auto& airport : views.airports) {
        text += "   " + airport.icao + ":";
        for (const auto& v : airport.views) text += " " + v.name;
        text += "\r\n";
    }
    text += "\r\nViews you have already saved are never changed.\r\n";
    return text;
}

}  // namespace

std::vector<std::string> importViews(Controller& controller, const std::filesystem::path& path) {
    const auto shared = share::read(path);
    if (const auto* error = std::get_if<share::ShareError>(&shared)) return {error->message};
    return controller.importViews(std::get<protocol::SavedViews>(shared));
}

std::vector<std::string> exportViews(const Controller& controller, const console::ExportViews& wanted,
                                     const std::filesystem::path& folder) {
    const auto views = controller.viewsToShare(wanted);
    if (const auto* none = std::get_if<std::string>(&views)) return {*none};
    const auto& shared = std::get<protocol::SavedViews>(views);
    const std::string which = wanted.all ? "all" : shared.airports.front().icao;
    const auto path = unusedZip(folder, "spyglass-views-" + which);
    if (!path) return {"[APP-EXPORT] can't find a free file name in " + toUtf8(folder)};
    if (const auto error = share::write(*path, shared, readme(shared)))
        return {error->message + ": " + toUtf8(*path)};
    std::size_t count = 0;
    for (const auto& a : shared.airports) count += a.views.size();
    return {"exported " + std::to_string(count) + (count == 1 ? " view" : " views") + " to " + toUtf8(*path),
            "share it as it is: it holds only the views' airports, names and camera positions"};
}

std::vector<std::string> carryOut(Controller& controller, const console::Command& command,
                                  Clock::time_point now, const std::filesystem::path& folder) {
    if (const auto* i = std::get_if<console::ImportViews>(&command))
        return importViews(controller, fromUtf8(i->path));
    if (const auto* e = std::get_if<console::ExportViews>(&command))
        return exportViews(controller, *e, folder);
    return controller.command(command, now);
}

}  // namespace spyglass::app
