#include "spyglass/msfs/label_panel.h"

#include <algorithm>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string_view>
#include <utility>

namespace spyglass::msfs {

namespace {

using nlohmann::json;

// More than any screen; a size over it isn't one.
constexpr int kMostPixels = 32768;

// Plain letters for the accented ones in airports' and airlines' names.
constexpr std::pair<std::string_view, std::string_view> kPlain[] = {
    {"A", "ÀÁÂÃÄÅ"},   {"C", "ÇĆČ"},      {"D", "Ð"},   {"E", "ÈÉÊË"},     {"I", "ÌÍÎÏ"}, {"L", "Ł"},
    {"N", "ÑŃŇ"},      {"O", "ÒÓÔÕÖØŌ"},  {"R", "Ř"},   {"S", "ŚŞŠ"},      {"T", "Ť"},    {"Th", "Þ"},
    {"U", "ÙÚÛÜŮ"},    {"Y", "Ý"},        {"Z", "ŹŻ"},  {"a", "àáâãäåāă"}, {"ae", "æ"},   {"c", "çćč"},
    {"d", "ðđ"},       {"e", "èéêëėęěế"}, {"g", "ğġ"},  {"i", "ìíîïĩīı"},  {"l", "ł"},    {"n", "ñńň"},
    {"o", "óôõöøōŏő"}, {"oe", "œ"},       {"r", "ř"},   {"s", "śşšș"},     {"ss", "ß"},   {"t", "ťț"},
    {"u", "ùúûüů"},    {"y", "ýÿ"},       {"z", "źżž"},
};

// `utf8` in plain letters, as MSFS draws a box for many accented ones. Any other character is left alone.
std::string plain(std::string_view utf8) {
    std::string out;
    for (std::size_t i = 0; i < utf8.size();) {
        std::size_t length = 1;
        while (i + length < utf8.size() && (static_cast<unsigned char>(utf8[i + length]) & 0xC0) == 0x80)
            ++length;
        const std::string_view letter = utf8.substr(i, length);
        const auto* row = length == 1 ? std::end(kPlain) : std::ranges::find_if(kPlain, [&](const auto& p) {
            return p.second.find(letter) != std::string_view::npos;
        });
        out += row == std::end(kPlain) ? letter : row->first;
        i += length;
    }
    return out;
}

json airport(const std::optional<label::Airport>& a) {
    if (!a) return nullptr;
    return {{"code", a->code}, {"city", plain(a->city)}};
}

// Names from outside may not be UTF-8: shown with a mark rather than not sent.
std::string textOf(const json& m) { return m.dump(-1, ' ', false, json::error_handler_t::replace); }

json placed(const label::Placement& p, label::Pixels size) {
    return {{"x", p.at.x}, {"y", p.at.y}, {"width", size.x}, {"below", p.below}, {"pointerX", p.pointerX}};
}

}  // namespace

std::string LabelPanel::messageFor(const std::optional<label::Label>& label,
                                   const std::vector<label::Tag>& tags, bool night) {
    const double viewWidth = label::kMsfsViewWidthPerHeight * picture_.y;
    json m = json::object();
    std::optional<label::Placement> card;
    label::Pixels size;
    if (label) {
        size = label::cardSize(label->card, picture_.y);
        card = label::place(label->spot, picture_, viewWidth, size);
    }
    if (card) {
        const label::Card& c = label->card;
        m = placed(*card, size);
        m["card"] = {{"callsign", c.callsign},
                     {"airlineCode", c.airlineCode},
                     {"airline", plain(c.airline)},
                     {"origin", airport(c.origin)},
                     {"destination", airport(c.destination)},
                     {"aircraft", c.aircraft},
                     {"altitude", c.altitude},
                     {"distance", c.distance}};
    }
    m["show"] = card.has_value();
    if (night) m["night"] = true;
    const auto places = placer_.place(tags, picture_, viewWidth, card, size);
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (!places[i]) continue;
        json t = placed(*places[i], label::tagSize(picture_.y));
        t["callsign"] = tags[i].callsign;
        t["aircraft"] = tags[i].aircraft;
        t["route"] = tags[i].route;
        t["altitude"] = tags[i].altitude;
        m["others"].push_back(std::move(t));
    }
    return textOf(m);
}

std::string LabelPanel::messageFor(const std::vector<label::RadarTag>& radar, bool night) {
    json m = {{"show", false}};
    if (night) m["night"] = true;
    json boxes = json::array();
    const auto places = radarPlacer_.place(radar, picture_, label::kMsfsViewWidthPerHeight * picture_.y);
    for (std::size_t i = 0; i < radar.size(); ++i) {
        if (!places[i]) continue;
        const label::RadarTag& t = radar[i];
        const label::RadarPlacement& p = *places[i];
        json box = {{"x", p.at.x},
                    {"y", p.at.y},
                    // From the box's top left, as it moves with the box.
                    {"line", {p.from.x - p.at.x, p.from.y - p.at.y, p.to.x - p.at.x, p.to.y - p.at.y}},
                    {"callsign", t.callsign},
                    {"wake", t.wake},
                    {"altitude", t.altitude},
                    {"trend", static_cast<int>(t.trend == label::Trend::Climbing) -
                                  static_cast<int>(t.trend == label::Trend::Descending)},
                    {"aircraft", t.aircraft},
                    {"distance", t.distance}};
        if (t.followed) box["followed"] = true;
        boxes.push_back(std::move(box));
    }
    m["radar"] = {{"width", label::radarSize(picture_.y).x}, {"boxes", std::move(boxes)}};
    return textOf(m);
}

bool LabelPanel::received(std::string_view message, Clock::time_point now) {
    const json m = json::parse(message, nullptr, false);
    if (!m.is_object()) return false;
    if (const auto said = m.find("toolbar"); said != m.end() && said->is_string()) {
        toolbarSaid_ = said->get<std::string>();
        return true;
    }
    const auto side = [&](const char* name) {
        const auto i = m.find(name);
        if (i == m.end() || !i->is_number_integer()) return -1;
        const auto v = i->get<std::int64_t>();
        return v >= 0 && v <= kMostPixels ? static_cast<int>(v) : -1;
    };
    const label::Pixels picture{side("width"), side("height")};
    if (picture.x < 0 || picture.y < 0) return false;
    if (picture.x == 0 || picture.y == 0) {
        heardAt_.reset();
        sentAt_.reset();
        return true;
    }
    if (!open(now)) sentAt_.reset();  // it may have been reloaded, and know nothing
    picture_ = picture;
    heardAt_ = now;
    return true;
}

bool LabelPanel::open(Clock::time_point now) const { return heardAt_ && now - *heardAt_ < kPanelQuiet; }

bool LabelPanel::askToOpen(bool wanted, Clock::time_point now) {
    if (!wanted) {
        wantedAt_.reset();
        askedAt_.reset();
        return false;
    }
    if (!wantedAt_) wantedAt_ = now;
    if (open(now) || (askedAt_ && now - *askedAt_ < kPanelAskEvery)) return false;
    askedAt_ = now;
    return true;
}

bool LabelPanel::opening(Clock::time_point now) const {
    return !open(now) && wantedAt_ && now - *wantedAt_ < kPanelOpensWithin;
}

std::optional<std::string> LabelPanel::toolbarSaid() { return std::exchange(toolbarSaid_, std::nullopt); }

std::optional<std::string> LabelPanel::next(const std::optional<label::Label>& label,
                                            const std::vector<label::Tag>& tags, bool night,
                                            Clock::time_point now) {
    if (!due(now)) return std::nullopt;
    return unlessKnown(messageFor(label, tags, night), now);
}

std::optional<std::string> LabelPanel::next(const std::vector<label::RadarTag>& radar, bool night,
                                            Clock::time_point now) {
    if (!due(now)) return std::nullopt;
    return unlessKnown(messageFor(radar, night), now);
}

bool LabelPanel::due(Clock::time_point now) const {
    return open(now) && !(sentAt_ && now - *sentAt_ < kLabelEvery);
}

std::optional<std::string> LabelPanel::unlessKnown(std::string message, Clock::time_point now) {
    if (sentAt_ && message == sent_ && now - *sentAt_ < kLabelResend) return std::nullopt;
    sentAt_ = now;
    sent_ = std::move(message);
    return sent_;
}

void LabelPanel::reset() {
    heardAt_.reset();
    sentAt_.reset();
    wantedAt_.reset();
    askedAt_.reset();
}

}  // namespace spyglass::msfs
