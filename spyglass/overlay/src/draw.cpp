#include "spyglass/overlay/draw.h"

#include <string>

namespace spyglass::overlay {

namespace {

using namespace Gdiplus;

// The card is laid out in units and scaled to pixels. Its look follows Flightradar24's AR view.
constexpr float kWidth = label::layout::width, kPointer = label::layout::pointer,
                kHeader = label::layout::header, kRoute = label::layout::route,
                kDetails = label::layout::details;
constexpr float kPad = 10, kRadius = 9;
// The most space a logo takes. label/tools/logos makes them to fit it.
const SizeF kLogoBox(146, 30);

// The colours of each look, as SpyglassLabel.css has them.
struct Palette {
    // Behind the callsign, the route and details, the airline, and the distance.
    Color header, body, airline, distance;
    // The callsign and the plane, the text, an airport not known, the airline's name, the distance, and the
    // line under the route.
    Color accent, ink, muted, airlineInk, distanceInk, line;
    // The aircraft's type on a tag.
    Color tagType;
    float logoAlpha;
};
const Palette kDay{{235, 78, 84, 88},   {225, 222, 222, 222}, {255, 255, 255, 255}, {255, 240, 193, 75},
                   {255, 240, 193, 75}, {255, 50, 54, 57},    {255, 110, 114, 118}, {255, 50, 54, 57},
                   {255, 50, 54, 57},   {255, 255, 255, 255}, {255, 255, 255, 255}, 1};
const Palette kNight{{235, 20, 23, 26},    {230, 38, 42, 46},    {255, 169, 174, 178}, {255, 117, 89, 28},
                     {255, 217, 171, 69},  {255, 211, 215, 218}, {255, 140, 145, 150}, {255, 29, 32, 35},
                     {255, 241, 230, 204}, {255, 75, 81, 87},    {255, 211, 215, 218}, 0.88f};

std::wstring wide(const std::string& utf8) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
}

// One line of text in `box`, made smaller until it fits, and cut short with an ellipsis if it can't.
void text(Graphics& g, const std::string& utf8, RectF box, float size, int style, Color colour,
          StringAlignment align, const FontFamily& family) {
    if (utf8.empty()) return;
    const std::wstring w = wide(utf8);
    const auto n = static_cast<INT>(w.size());
    StringFormat format(StringFormat::GenericTypographic());
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    format.SetAlignment(align);
    format.SetLineAlignment(StringAlignmentCenter);
    const float least = size * 0.7f;
    for (;; size *= 0.94f) {
        const Font font(&family, size, style, UnitPixel);
        RectF needed;
        g.MeasureString(w.c_str(), n, &font, PointF(0, 0), &format, &needed);
        if (needed.Width > box.Width && size > least) continue;
        const SolidBrush brush(colour);
        g.DrawString(w.c_str(), n, &font, box, &format, &brush);
        return;
    }
}

// The same in the card's font.
void text(Graphics& g, const std::string& utf8, RectF box, float size, int style, Color colour,
          StringAlignment align) {
    const FontFamily segoe(L"Segoe UI");
    text(g, utf8, box, size, style, colour, align,
         segoe.IsAvailable() ? segoe : *FontFamily::GenericSansSerif());
}

// The colours of a controller's box in each look, as SpyglassLabel.css has them.
struct RadarPalette {
    Color back, ink, border, thinBorder;
};
const RadarPalette kRadarDay{
    {219, 214, 224, 238}, {255, 20, 24, 28}, {255, 217, 184, 48}, {255, 195, 204, 212}};
const RadarPalette kRadarNight{
    {219, 24, 30, 38}, {255, 219, 227, 234}, {255, 179, 148, 44}, {255, 123, 135, 146}};

// An arrow up or down, its middle at (x, y).
void arrow(Graphics& g, float x, float y, bool up, Color colour) {
    const float tip = up ? -7.0f : 7.0f, wing = up ? -2.5f : 2.5f;
    const Pen pen(colour, 1.8f);
    g.DrawLine(&pen, x, y - tip, x, y + tip);
    const PointF head[] = {{x - 4, y + wing}, {x, y + tip}, {x + 4, y + wing}};
    g.DrawLines(&pen, head, 3);
}

// A plane flying right, its middle at (x, y).
void plane(Graphics& g, float x, float y, float size, Color colour) {
    // Half of it, from the nose along the top edge to the tail; the other half mirrors it.
    constexpr float kHalf[][2] = {{0.50f, 0},       {0.42f, -0.06f},  {0.14f, -0.07f},  {-0.10f, -0.45f},
                                  {-0.20f, -0.45f}, {-0.08f, -0.07f}, {-0.34f, -0.06f}, {-0.43f, -0.18f},
                                  {-0.50f, -0.18f}, {-0.45f, 0}};
    constexpr std::size_t n = std::size(kHalf);
    PointF points[2 * n];
    for (std::size_t i = 0; i < n; ++i) {
        points[i] = PointF(x + kHalf[i][0] * size, y + kHalf[i][1] * size);
        points[2 * n - 1 - i] = PointF(x + kHalf[i][0] * size, y - kHalf[i][1] * size);
    }
    const SolidBrush brush(colour);
    g.FillPolygon(&brush, points, static_cast<INT>(2 * n));
}

// An airport on one line, its code and then its city.
void airport(Graphics& g, const std::optional<label::Airport>& a, float x, float y, float width,
             const Palette& look) {
    constexpr float kCode = 47;
    if (!a) {
        text(g, "?", RectF(x, y, kCode, kRoute), 18, FontStyleBold, look.muted, StringAlignmentNear);
        return;
    }
    text(g, a->code, RectF(x, y, kCode, kRoute), 18, FontStyleBold, look.ink, StringAlignmentNear);
    text(g, a->city, RectF(x + kCode, y, width - kCode, kRoute), 14, FontStyleRegular, look.ink,
         StringAlignmentNear);
}

// The plate a card and a tag are drawn on, in units: a body with round corners under a pointer, or over it.
class Plate {
  public:
    // `g` is scaled to units.
    Plate(Graphics& g, SizeF body, float radius, float pointer) : g_(g), body_(body), pointer_(pointer) {
        const float d = 2 * radius;
        outline_.AddArc(0.0f, 0.0f, d, d, 180, 90);
        outline_.AddArc(body.Width - d, 0.0f, d, d, 270, 90);
        outline_.AddArc(body.Width - d, body.Height - d, d, d, 0, 90);
        outline_.AddArc(0.0f, body.Height - d, d, d, 90, 90);
        outline_.CloseFigure();
    }

    // The pointer, its tip at `x`, up from the body for a label `below` its aircraft. It takes the colour of
    // the part it touches. Leaves the body's top left at (0, 0), so it goes first.
    void pointTo(float x, bool below, Color top, Color bottom) {
        const float height = body_.Height + pointer_;
        const PointF up[] = {{x - pointer_, pointer_}, {x, 0}, {x + pointer_, pointer_}};
        const PointF down[] = {{x - pointer_, body_.Height}, {x, height}, {x + pointer_, body_.Height}};
        const SolidBrush brush(below ? top : bottom);
        g_.FillPolygon(&brush, below ? up : down, 3);
        if (below) g_.TranslateTransform(0, pointer_);
    }

    // Part of the body: the outline cut to it, so the corners stay smooth.
    void fill(Color colour, RectF part) {
        const GraphicsState before = g_.Save();
        g_.SetClip(part, CombineModeIntersect);
        const SolidBrush brush(colour);
        g_.FillPath(&brush, &outline_);
        g_.Restore(before);
    }

  private:
    Graphics& g_;
    SizeF body_;
    float pointer_;
    GraphicsPath outline_;
};

void smooth(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    // ClearType needs an opaque background.
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
}

Picture blank(label::Pixels at, label::Pixels size) {
    return {std::make_unique<Bitmap>(size.x, size.y, PixelFormat32bppPARGB), at, size};
}

}  // namespace

std::unique_ptr<Bitmap> loadPicture(const std::wstring& file) {
    Bitmap onDisk(file.c_str());
    if (onDisk.GetLastStatus() != Ok || onDisk.GetWidth() == 0 || onDisk.GetHeight() == 0) return nullptr;
    // A Bitmap keeps its file open and reads it as needed: this copy doesn't.
    const auto w = static_cast<INT>(onDisk.GetWidth()), h = static_cast<INT>(onDisk.GetHeight());
    auto picture = std::make_unique<Bitmap>(w, h, PixelFormat32bppPARGB);
    Graphics g(picture.get());
    if (g.DrawImage(&onDisk, Rect(0, 0, w, h), 0, 0, w, h, UnitPixel) != Ok) return nullptr;
    return picture;
}

Picture draw(const label::Card& card, const label::Placement& place, label::Pixels size, Bitmap* logo,
             bool night) {
    const Palette& look = night ? kNight : kDay;
    Picture out = blank(place.at, size);
    Graphics g(out.bitmap.get());
    smooth(g);
    const float scale = static_cast<float>(size.x) / kWidth;
    g.ScaleTransform(scale, scale);
    const float body = label::heightUnits(card) - kPointer;
    Plate plate(g, SizeF(kWidth, body), kRadius, kPointer);
    plate.pointTo(static_cast<float>(place.pointerX) / scale, place.below, look.header, look.body);

    const bool airline = logo || !card.airline.empty();
    const float callsignWidth = airline ? kWidth * 0.46f : kWidth;
    plate.fill(look.header, RectF(0, 0, callsignWidth, kHeader));
    text(g, card.callsign, RectF(kPad, 0, callsignWidth - 2 * kPad, kHeader), 22, FontStyleRegular,
         look.accent, StringAlignmentNear);
    if (airline) {
        plate.fill(look.airline, RectF(callsignWidth, 0, kWidth - callsignWidth, kHeader));
        const float middle = (callsignWidth + kWidth) / 2;
        if (logo) {
            const auto w = static_cast<float>(logo->GetWidth()), h = static_cast<float>(logo->GetHeight());
            const float fit = std::min(kLogoBox.Width / w, kLogoBox.Height / h);
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            ColorMatrix fade = {{{1, 0, 0, 0, 0},
                                 {0, 1, 0, 0, 0},
                                 {0, 0, 1, 0, 0},
                                 {0, 0, 0, look.logoAlpha, 0},
                                 {0, 0, 0, 0, 1}}};
            ImageAttributes faded;
            faded.SetColorMatrix(&fade);
            g.DrawImage(logo, RectF(middle - w * fit / 2, (kHeader - h * fit) / 2, w * fit, h * fit), 0, 0, w,
                        h, UnitPixel, &faded);
        } else {
            text(g, card.airline, RectF(callsignWidth + kPad, 0, kWidth - callsignWidth - 2 * kPad, kHeader),
                 17, FontStyleBold, look.airlineInk, StringAlignmentCenter);
        }
    }

    plate.fill(look.body, RectF(0, kHeader, kWidth, body - kHeader));
    float y = kHeader;
    if (label::hasRoute(card)) {
        const float side = kWidth / 2 - 14 - kPad;
        airport(g, card.origin, kPad, y, side, look);
        airport(g, card.destination, kWidth / 2 + 16, y, side, look);
        plane(g, kWidth / 2, y + kRoute / 2, 20, look.accent);
        y += kRoute;
        const SolidBrush line(look.line);
        g.FillRectangle(&line, RectF(0, y - 1, kWidth, 2));
    }
    // The type, the altitude and the distance on one line.
    const float tag = 108, type = 58;
    text(g, card.aircraft, RectF(kPad, y, type, kDetails), 17, FontStyleBold, look.ink, StringAlignmentNear);
    const float altitude = card.aircraft.empty() ? kPad : kPad + type;
    text(g, card.altitude, RectF(altitude, y, kWidth - tag - altitude - 4, kDetails), 17, FontStyleRegular,
         look.ink, StringAlignmentNear);
    const SolidBrush distance(look.distance);
    g.FillRectangle(&distance, RectF(kWidth - tag, y + 3, tag, 22));
    text(g, card.distance, RectF(kWidth - tag, y + 3, tag, 22), 15, FontStyleRegular, look.distanceInk,
         StringAlignmentCenter);
    return out;
}

Picture draw(const label::Tag& tag, const label::Placement& place, label::Pixels size, bool night) {
    namespace lay = label::tag_layout;
    const Palette& look = night ? kNight : kDay;
    Picture out = blank(place.at, size);
    Graphics g(out.bitmap.get());
    smooth(g);
    const float scale = static_cast<float>(size.x) / lay::width;
    g.ScaleTransform(scale, scale);
    Plate plate(g, SizeF(lay::width, lay::header + lay::details), 6, lay::pointer);
    plate.pointTo(static_cast<float>(place.pointerX) / scale, place.below, look.header, look.body);
    plate.fill(look.header, RectF(0, 0, lay::width, lay::header));
    plate.fill(look.body, RectF(0, lay::header, lay::width, lay::details));

    constexpr float kTagPad = 7, kType = 42, kAltitude = 64;
    constexpr float kInside = lay::width - 2 * kTagPad;
    text(g, tag.callsign, RectF(kTagPad, 0, kInside - kType, lay::header), 16, FontStyleRegular, look.accent,
         StringAlignmentNear);
    text(g, tag.aircraft, RectF(lay::width - kTagPad - kType, 0, kType, lay::header), 13, FontStyleBold,
         look.tagType, StringAlignmentFar);
    text(g, tag.route, RectF(kTagPad, lay::header, kInside - kAltitude, lay::details), 13, FontStyleBold,
         look.ink, StringAlignmentNear);
    text(g, tag.altitude, RectF(lay::width - kTagPad - kAltitude, lay::header, kAltitude, lay::details), 13,
         FontStyleRegular, look.ink, StringAlignmentFar);
    return out;
}

Picture draw(const label::RadarTag& tag, const label::RadarPlacement& place, label::Pixels size, bool night) {
    namespace lay = label::radar_layout;
    const RadarPalette& look = night ? kRadarNight : kRadarDay;
    const Color edge = tag.followed ? look.border : look.thinBorder;
    const float scale = static_cast<float>(size.x) / lay::width;
    const float lineWidth = (tag.followed ? 3.0f : 1.8f) * scale;

    // The box and the line's far end, with room for the line's width.
    const int room = static_cast<int>(lineWidth) + 1;
    Picture out;
    out.at = {std::min(place.at.x, place.to.x - room), std::min(place.at.y, place.to.y - room)};
    out.size = {std::max(place.at.x + size.x, place.to.x + room) - out.at.x,
                std::max(place.at.y + size.y, place.to.y + room) - out.at.y};
    out.bitmap = std::make_unique<Bitmap>(out.size.x, out.size.y, PixelFormat32bppPARGB);
    Graphics g(out.bitmap.get());
    smooth(g);
    const Pen leader(edge, lineWidth);
    g.DrawLine(&leader, static_cast<float>(place.from.x - out.at.x),
               static_cast<float>(place.from.y - out.at.y), static_cast<float>(place.to.x - out.at.x),
               static_cast<float>(place.to.y - out.at.y));

    g.TranslateTransform(static_cast<float>(place.at.x - out.at.x),
                         static_cast<float>(place.at.y - out.at.y));
    g.ScaleTransform(scale, scale);
    const float border = tag.followed ? lay::border : lay::thinBorder;
    // The box replaces the line's end under it, rather than showing it through.
    g.SetCompositingMode(CompositingModeSourceCopy);
    const SolidBrush edgeBrush(edge), back(look.back);
    g.SetSmoothingMode(SmoothingModeNone);
    g.FillRectangle(&edgeBrush, RectF(0, 0, lay::width, lay::height));
    g.FillRectangle(&back, RectF(border, border, lay::width - 2 * border, lay::height - 2 * border));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetCompositingMode(CompositingModeSourceOver);

    const FontFamily consolas(L"Consolas");
    const FontFamily& family = consolas.IsAvailable() ? consolas : *FontFamily::GenericMonospace();
    const float left = lay::border + lay::padding, width = lay::width - 2 * left;
    const float top = (lay::height - 3 * lay::line) / 2;
    // A line's two ends, the right one `rightWidth` wide.
    const auto row = [&](int n, const std::string& start, const std::string& end, float rightWidth) {
        const float y = top + static_cast<float>(n) * lay::line;
        text(g, start, RectF(left, y, width - rightWidth, lay::line), lay::text, FontStyleRegular, look.ink,
             StringAlignmentNear, family);
        text(g, end, RectF(left + width - rightWidth, y, rightWidth, lay::line), lay::text, FontStyleRegular,
             look.ink, StringAlignmentFar, family);
    };
    row(0, tag.callsign, tag.wake, tag.wake.empty() ? 0.0f : 18.0f);
    row(1, tag.altitude, tag.aircraft, 54);
    row(2, tag.distance, "NM", 30);
    if (tag.trend != label::Trend::Level && !tag.altitude.empty())
        arrow(g, left + 64, top + 1.5f * lay::line, tag.trend == label::Trend::Climbing, look.ink);
    return out;
}

bool Artist::start() {
    if (gdiplus_) return true;
    const GdiplusStartupInput input;
    if (GdiplusStartup(&gdiplus_, &input, nullptr) != Ok) gdiplus_ = 0;
    return gdiplus_ != 0;
}

void Artist::stop() {
    logo_.reset();  // before GDI+ stops
    logoOf_.clear();
    if (gdiplus_) GdiplusShutdown(gdiplus_);
    gdiplus_ = 0;
}

Bitmap* Artist::logoFor(const std::string& code) {
    if (code == logoOf_) return logo_.get();
    logoOf_ = code;
    logo_.reset();
    if (code.empty()) return nullptr;
    logo_ = loadPicture((logos_ / (code + ".png")).wstring());
    log_(std::string("[OVL-LOGO] ") + (logo_ ? "found a" : "no") + " logo for " + code);
    return logo_.get();
}

Picture Artist::draw(const label::Shown& shown) {
    const label::Look& look = shown.look;
    const label::Pixels at = shown.at;
    const label::Placement place{.at = at, .below = look.below, .pointerX = look.pointerX};
    if (const auto* card = std::get_if<label::Card>(&look.what))
        return overlay::draw(*card, place, look.size, logoFor(card->airlineCode), look.night);
    if (const auto* tag = std::get_if<label::Tag>(&look.what))
        return overlay::draw(*tag, place, look.size, look.night);
    const auto along = [&](label::Pixels p) { return label::Pixels{at.x + p.x, at.y + p.y}; };
    return overlay::draw(std::get<label::RadarTag>(look.what),
                         label::RadarPlacement{.at = at, .from = along(look.from), .to = along(look.to)},
                         look.size, look.night);
}

}  // namespace spyglass::overlay
