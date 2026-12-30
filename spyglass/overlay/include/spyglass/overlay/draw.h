#pragma once

#include <windows.h>
// gdiplus.h needs objidl.h, which WIN32_LEAN_AND_MEAN leaves out, and min and max, which NOMINMAX does.
#include <objidl.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
namespace Gdiplus {
using std::max;
using std::min;
}  // namespace Gdiplus
#include <gdiplus.h>

#include "spyglass/label/label.h"
#include "spyglass/label/look.h"
#include "spyglass/label/radar.h"

namespace spyglass::overlay {

/// A label drawn, and where its top left goes in the sim's picture. Premultiplied alpha, as a layered window
/// takes it.
struct Picture {
    std::unique_ptr<Gdiplus::Bitmap> bitmap;
    label::Pixels at, size;
};

/// Draws labels with GDI+, for Spyglass's own windows and for X-Plane's plugin alike, so they look the same.
class Artist {
  public:
    /// `logos` is the folder of airline logos, `<ICAO designator>.png` each; `log` takes a line about each
    /// airline looked up there.
    Artist(std::filesystem::path logos, std::function<void(const std::string&)> log)
        : logos_(std::move(logos)), log_(std::move(log)) {}
    ~Artist() { stop(); }
    Artist(const Artist&) = delete;
    Artist& operator=(const Artist&) = delete;

    /// Starts GDI+, unless it is started. Returns whether it is.
    bool start();

    /// Stops GDI+. Every `Picture` drawn must be gone.
    void stop();

    /// `shown` drawn. `start` must have returned true.
    Picture draw(const label::Shown& shown);

  private:
    // The logo for `code`, three letters or empty; read again only for another airline.
    Gdiplus::Bitmap* logoFor(const std::string& code);

    std::filesystem::path logos_;
    std::function<void(const std::string&)> log_;
    ULONG_PTR gdiplus_ = 0;
    std::string logoOf_;
    std::unique_ptr<Gdiplus::Bitmap> logo_;
};

/// The PNG at `file`, or nothing if it is missing or isn't a picture. The file isn't kept open.
std::unique_ptr<Gdiplus::Bitmap> loadPicture(const std::wstring& file);

/// `card` drawn in `size`, placed as `place` says. `logo` takes the place of the airline's name, if
/// given. Dark for `night`. GDI+ must be started.
Picture draw(const label::Card& card, const label::Placement& place, label::Pixels size,
             Gdiplus::Bitmap* logo, bool night);

/// `tag` drawn likewise.
Picture draw(const label::Tag& tag, const label::Placement& place, label::Pixels size, bool night);

/// A controller's box of `size` and its line, drawn likewise.
Picture draw(const label::RadarTag& tag, const label::RadarPlacement& place, label::Pixels size, bool night);

}  // namespace spyglass::overlay
