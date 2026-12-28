#pragma once

#include <windows.h>
// gdiplus.h needs objidl.h, which WIN32_LEAN_AND_MEAN leaves out, and min and max, which NOMINMAX does.
#include <objidl.h>

#include <algorithm>
#include <memory>
#include <string>
namespace Gdiplus {
using std::max;
using std::min;
}  // namespace Gdiplus
#include <gdiplus.h>

#include "spyglass/label/label.h"
#include "spyglass/label/radar.h"

namespace spyglass::overlay {

/// The PNG at `file`, or nothing if it is missing or isn't a picture. The file isn't kept open.
std::unique_ptr<Gdiplus::Bitmap> loadPicture(const std::wstring& file);

/// A label drawn, and where its top left goes in the sim's picture. Premultiplied alpha, as a layered window
/// takes it.
struct Picture {
    std::unique_ptr<Gdiplus::Bitmap> bitmap;
    label::Pixels at, size;
};

/// `card` drawn in `size`, placed as `place` says. `logo` takes the place of the airline's name, if
/// given. Dark for `night`. GDI+ must be started.
Picture draw(const label::Card& card, const label::Placement& place, label::Pixels size,
             Gdiplus::Bitmap* logo, bool night);

/// `tag` drawn likewise.
Picture draw(const label::Tag& tag, const label::Placement& place, label::Pixels size, bool night);

/// A controller's box of `size` and its line, drawn likewise.
Picture draw(const label::RadarTag& tag, const label::RadarPlacement& place, label::Pixels size, bool night);

}  // namespace spyglass::overlay
