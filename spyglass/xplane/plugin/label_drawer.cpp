#include "label_drawer.h"

#include <XPLMGraphics.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <ranges>
#include <utility>

#include "spyglass/overlay/draw.h"
// After windows.h, which it needs.
#include <GL/gl.h>

namespace spyglass::xplane {

namespace {

using label::Pixels;

// Later than the OpenGL 1.1 of Windows' own header.
constexpr GLenum kBgra = 0x80E1;
constexpr GLint kClampToEdge = 0x812F;

// The most labels drawn anew in one frame, so that many at once don't hold X-Plane up: the rest follow in the
// next.
constexpr int kMostDrawn = 2;

// Where the user's airline logos are: the app's data folder.
std::filesystem::path logoFolder() {
    const wchar_t* data = _wgetenv(L"LOCALAPPDATA");
    return std::filesystem::path(data ? data : L"") / "Spyglass" / "logos";
}

// A label's picture, and the texture it is drawn with.
struct Texture {
    int id = 0;
    // The aircraft it is on, or was last.
    std::string callsign;
    // What it shows, how large that is, and its top left from the corner of the card, tag or box.
    std::optional<label::Look> look;
    Pixels size, corner;
    // Blue, green, red and alpha, a byte each, from the top row down.
    std::vector<std::uint32_t> pixels;
};

// The pixels of `bitmap`, not premultiplied, as X-Plane blends; none if it can't be read.
std::vector<std::uint32_t> pixelsOf(Gdiplus::Bitmap& bitmap, Pixels size) {
    const Gdiplus::Rect all(0, 0, size.x, size.y);
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y));
    Gdiplus::BitmapData data{};
    data.Width = static_cast<UINT>(size.x);
    data.Height = static_cast<UINT>(size.y);
    data.PixelFormat = PixelFormat32bppARGB;
    data.Stride = size.x * 4;
    data.Scan0 = pixels.data();
    if (bitmap.LockBits(&all, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeUserInputBuf,
                        PixelFormat32bppARGB, &data) != Gdiplus::Ok)
        return {};
    bitmap.UnlockBits(&data);
    return pixels;
}

// Binds `t`'s texture and puts its picture there. `XPLMBindTexture2d` seems to do nothing for the texture it
// bound last, even if X-Plane or another plugin has bound its own with OpenGL since: a label alone in the
// picture vanished in X-Plane (2026-12-30). Hence no texture first, and OpenGL's own call after.
void bind(const Texture& t) {
    XPLMBindTexture2d(0, 0);
    XPLMBindTexture2d(t.id, 0);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(t.id));
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.size.x, t.size.y, 0, kBgra, GL_UNSIGNED_BYTE, t.pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
}

}  // namespace

struct LabelDrawer::Impl {
    std::function<void(const std::string&)> log;
    overlay::Artist artist;
    // As many as there have been labels at once.
    std::vector<Texture> textures;
    bool failureLogged = false;

    explicit Impl(const std::function<void(const std::string&)>& l) : log(l), artist(logoFolder(), l) {}

    // The texture for the label on `callsign`: the one it had, or else one whose aircraft isn't in `labels`,
    // or a new one.
    Texture& textureFor(const std::string& callsign, const std::vector<label::Shown>& labels) {
        const auto had = std::ranges::find(textures, callsign, &Texture::callsign);
        if (had != textures.end()) return *had;
        const auto free = std::ranges::find_if(textures, [&](const Texture& t) {
            return std::ranges::find(labels, t.callsign, &label::Shown::callsign) == labels.end();
        });
        Texture& t = free != textures.end() ? *free : textures.emplace_back();
        if (t.id == 0) XPLMGenerateTextureNumbers(&t.id, 1);
        t.callsign = callsign;
        t.look.reset();
        return t;
    }

    // Draws `t` anew for `shown`.
    void redraw(Texture& t, const label::Shown& shown) {
        const overlay::Picture picture = artist.draw(shown);
        t.look.reset();
        t.pixels = pixelsOf(*picture.bitmap, picture.size);
        if (t.pixels.empty()) {
            if (!failureLogged) log("[XPL-LABEL] can't read a label's picture: it isn't shown");
            failureLogged = true;
            return;
        }
        t.size = picture.size;
        t.corner = {picture.at.x - shown.at.x, picture.at.y - shown.at.y};
        t.look = shown.look;
    }
};

LabelDrawer::LabelDrawer(std::function<void(const std::string&)> log) : impl_(std::make_unique<Impl>(log)) {}

LabelDrawer::~LabelDrawer() = default;

bool LabelDrawer::start() {
    if (impl_->artist.start()) return true;
    impl_->log("[XPL-LABEL] GDI+ doesn't start: Spyglass draws the labels in windows of its own");
    return false;
}

void LabelDrawer::draw(const std::vector<label::Shown>& labels, Scale scale) {
    int drawnNow = 0;
    std::vector<std::pair<const Texture*, Pixels>> ready;
    // `textureFor` may move them.
    impl_->textures.reserve(impl_->textures.size() + labels.size());
    for (const label::Shown& shown : labels) {
        Texture& t = impl_->textureFor(shown.callsign, labels);
        // What it says may wait for the next frame, but not where it is.
        if ((!t.look || !label::willDo(*t.look, shown.look)) && drawnNow < kMostDrawn) {
            ++drawnNow;
            impl_->redraw(t, shown);
        }
        // One still to be drawn on another side of its aircraft would point away from it.
        if (t.look && label::sameSide(*t.look, shown.look))
            ready.emplace_back(&t, Pixels{shown.at.x + t.corner.x, shown.at.y + t.corner.y});
    }

    // Textures and blending, and no fog, lighting or depth.
    XPLMSetGraphicsState(0, 1, 0, 0, 1, 0, 0);
    glColor4f(1, 1, 1, 1);
    // The followed aircraft's, which comes first, over the others' lines.
    for (const auto& [texture, at] : ready | std::views::reverse) {
        const float left = static_cast<float>(at.x) / scale.pixels,
                    right = static_cast<float>(at.x + texture->size.x) / scale.pixels,
                    top = scale.height - static_cast<float>(at.y) / scale.pixels,
                    bottom = scale.height - static_cast<float>(at.y + texture->size.y) / scale.pixels;
        bind(*texture);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 1);
        glVertex2f(left, bottom);
        glTexCoord2f(0, 0);
        glVertex2f(left, top);
        glTexCoord2f(1, 0);
        glVertex2f(right, top);
        glTexCoord2f(1, 1);
        glVertex2f(right, bottom);
        glEnd();
    }
}

void LabelDrawer::stop() {
    for (const Texture& t : impl_->textures) {
        const auto id = static_cast<GLuint>(t.id);
        glDeleteTextures(1, &id);
    }
    impl_->textures.clear();
    impl_->artist.stop();
}

}  // namespace spyglass::xplane
