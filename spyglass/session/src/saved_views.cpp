#include "spyglass/session/saved_views.h"

#include <algorithm>
#include <cmath>

namespace spyglass::session {

namespace {

bool isLetter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
char upper(char c) { return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c; }
char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

auto named(const ViewName& name) {
    return [&name](const NamedView& v) { return v.name == name; };
}

double groundDistanceM(rig::GeoPoint a, rig::GeoPoint b) {
    const rig::Enu offset = rig::toEnu(a, b);
    return std::hypot(offset.eastM, offset.northM);
}

bool same(const View& a, const View& b) {
    return a.camera().latDeg == b.camera().latDeg && a.camera().lonDeg == b.camera().lonDeg &&
           a.camera().altM == b.camera().altM && a.aim().headingDeg == b.aim().headingDeg &&
           a.aim().pitchDeg == b.aim().pitchDeg && a.zoom() == b.zoom();
}

// `name` itself for 1, else `<name>-<n>`, cut short to fit.
ViewName numbered(const ViewName& name, std::size_t n) {
    if (n == 1) return name;
    const std::string suffix = "-" + std::to_string(n);
    return *ViewName::parse(name.value().substr(0, kMaxViewNameLength - suffix.size()) + suffix);
}

}  // namespace

std::optional<Icao> Icao::parse(std::string_view raw) {
    if (raw.size() != 4 || !std::all_of(raw.begin(), raw.end(), isLetter)) return std::nullopt;
    std::string value(raw);
    std::transform(value.begin(), value.end(), value.begin(), upper);
    return Icao(std::move(value));
}

std::optional<ViewName> ViewName::parse(std::string_view raw) {
    if (raw.empty() || raw.size() > kMaxViewNameLength) return std::nullopt;
    const auto allowed = [](char c) { return isLetter(c) || isDigit(c) || c == '-' || c == '_'; };
    if (!std::all_of(raw.begin(), raw.end(), allowed)) return std::nullopt;
    std::string value(raw);
    std::transform(value.begin(), value.end(), value.begin(), lower);
    return ViewName(std::move(value));
}

SavedViews::SavedViews(std::vector<AirportViews> airports) {
    for (auto& read : airports) {
        if (read.views.empty() || mutableAt(read.icao) || airports_.size() == kMaxAirports) continue;
        AirportViews kept{read.icao, {}, std::nullopt};
        for (auto& v : read.views) {
            if (kept.views.size() == kMaxViewsPerAirport) break;
            if (std::none_of(kept.views.begin(), kept.views.end(), named(v.name))) kept.views.push_back(v);
        }
        if (read.marked && std::any_of(kept.views.begin(), kept.views.end(), named(*read.marked)))
            kept.marked = read.marked;
        airports_.push_back(std::move(kept));
    }
}

SaveResult SavedViews::save(const Icao& icao, const ViewName& name, const View& view) {
    AirportViews* airport = mutableAt(icao);
    if (!airport) {
        if (airports_.size() == kMaxAirports) return SaveResult::Full;
        airport = &airports_.emplace_back(AirportViews{icao, {}, std::nullopt});
    }
    const auto it = std::find_if(airport->views.begin(), airport->views.end(), named(name));
    if (it != airport->views.end()) {
        it->view = view;
        return SaveResult::Replaced;
    }
    if (airport->views.size() == kMaxViewsPerAirport) return SaveResult::Full;
    airport->views.push_back({name, view});
    return SaveResult::Added;
}

SaveResult SavedViews::saveAt(std::size_t place, const Icao& icao, const ViewName& name, const View& view) {
    const SaveResult result = save(icao, name, view);
    if (result != SaveResult::Added) return result;
    auto& views = mutableAt(icao)->views;
    if (place < views.size())
        std::rotate(views.begin() + static_cast<std::ptrdiff_t>(place), views.end() - 1, views.end());
    return result;
}

Merged SavedViews::merge(const AirportViews& theirs) {
    Merged merged;
    const bool isNew = !at(theirs.icao);
    for (const NamedView& v : theirs.views) {
        // An airport's views are limited, so a free name or the same view is always found.
        std::size_t n = 1;
        std::optional<View> taken;
        while ((taken = find(theirs.icao, numbered(v.name, n))) && !same(*taken, v.view)) ++n;
        const ViewName name = numbered(v.name, n);
        if (taken) {
            ++merged.already;
        } else if (save(theirs.icao, name, v.view) == SaveResult::Full) {
            ++merged.full;
        } else {
            merged.added.push_back(name);
            if (n > 1) ++merged.renamed;
        }
    }
    if (isNew && theirs.marked) markDefault(theirs.icao, *theirs.marked);
    return merged;
}

std::optional<View> SavedViews::find(const Icao& icao, const ViewName& name) const {
    const AirportViews* airport = at(icao);
    if (!airport) return std::nullopt;
    const auto it = std::find_if(airport->views.begin(), airport->views.end(), named(name));
    if (it == airport->views.end()) return std::nullopt;
    return it->view;
}

bool SavedViews::remove(const Icao& icao, const ViewName& name) {
    AirportViews* airport = mutableAt(icao);
    if (!airport || std::erase_if(airport->views, named(name)) == 0) return false;
    if (airport->marked == name) airport->marked.reset();
    std::erase_if(airports_, [](const AirportViews& a) { return a.views.empty(); });
    return true;
}

RenameResult SavedViews::rename(const Icao& icao, const ViewName& from, const ViewName& to) {
    if (!find(icao, from)) return RenameResult::Missing;
    if (find(icao, to)) return RenameResult::Taken;
    AirportViews& airport = *mutableAt(icao);
    std::find_if(airport.views.begin(), airport.views.end(), named(from))->name = to;
    if (airport.marked == from) airport.marked = to;
    return RenameResult::Renamed;
}

bool SavedViews::markDefault(const Icao& icao, const ViewName& name) {
    AirportViews* airport = mutableAt(icao);
    if (!airport || !find(icao, name)) return false;
    airport->marked = name;
    return true;
}

std::optional<ViewName> SavedViews::defaultView(const Icao& icao) const {
    const AirportViews* airport = at(icao);
    if (!airport) return std::nullopt;
    if (airport->marked) return airport->marked;
    return airport->views.front().name;
}

const AirportViews* SavedViews::at(const Icao& icao) const {
    const auto it = std::find_if(airports_.begin(), airports_.end(),
                                 [&](const AirportViews& a) { return a.icao == icao; });
    return it == airports_.end() ? nullptr : &*it;
}

AirportViews* SavedViews::mutableAt(const Icao& icao) {
    const auto it = std::find_if(airports_.begin(), airports_.end(),
                                 [&](const AirportViews& a) { return a.icao == icao; });
    return it == airports_.end() ? nullptr : &*it;
}

bool SavedViews::isNear(const Icao& icao, rig::GeoPoint camera) const {
    const AirportViews* airport = at(icao);
    return airport && std::any_of(airport->views.begin(), airport->views.end(), [&](const NamedView& v) {
               return groundDistanceM(camera, v.view.camera()) <= kNearbyM;
           });
}

std::optional<Icao> SavedViews::nearby(rig::GeoPoint camera) const {
    std::optional<Icao> found;
    for (const auto& airport : airports_) {
        if (!isNear(airport.icao, camera)) continue;
        if (found) return std::nullopt;
        found = airport.icao;
    }
    return found;
}

}  // namespace spyglass::session
