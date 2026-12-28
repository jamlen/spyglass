#include "spyglass/vatsim/plans.h"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "spyglass/rig/callsign.h"
#include "spyglass/rig/icao.h"

namespace spyglass::vatsim {

namespace {

using nlohmann::json;

std::string code(const json& plan, const char* name) {
    const auto i = plan.find(name);
    if (i == plan.end() || !i->is_string()) return "";
    return rig::icaoCode(i->get_ref<const std::string&>()).value_or("");
}

bool isLetter(char c) { return c >= 'A' && c <= 'Z'; }
std::string capitals(std::string_view text) {
    std::string out(text);
    for (char& c : out)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return out;
}
bool isDigit(char c) { return c >= '0' && c <= '9'; }

// Words that start something else in the remarks: the flight plan's own fields (ICAO Doc 4444, item 18), and
// others pilots often write.
constexpr std::string_view kNotNames[] = {
    "STS",  "PBN",   "NAV",      "COM",    "DAT",      "SUR", "DEP", "DEST",     "DOF",  "REG",
    "EET",  "SEL",   "TYP",      "TYPE",   "CODE",     "DLE", "OPR", "ORGN",     "PER",  "ALTN",
    "RALT", "TALT",  "RIF",      "RVR",    "RMK",      "POB", "WEB", "ICAO",     "IATA", "TCAS",
    "ACAS", "ACARS", "SIMBRIEF", "SQUAWK", "VATSIMVA", "OR",  "CS",  "CALLSIGN", "RTF"};

// The longest a radio callsign is taken to be; ICAO's have at most three words.
constexpr std::size_t kMostWords = 3, kMostLetters = 28;

// The name at the start of `text`, or nothing.
std::string nameAt(std::string_view text) {
    std::vector<std::string_view> words;
    bool cutShort = false;  // by a word that isn't part of it, not by a mark
    for (;;) {
        while (text.starts_with(' ')) text.remove_prefix(1);
        const auto end = std::ranges::find_if(
            text, [](char c) { return !isLetter(c) && !isDigit(c) && c != '-' && c != '\'' && c != '.'; });
        const std::string_view word = text.substr(0, static_cast<std::size_t>(end - text.begin()));
        if (word.empty() || !isLetter(word.front())) {
            cutShort = !word.empty() && word.front() != '-';
            break;
        }
        // A word with a digit or a dot is a number or a website.
        if (std::ranges::find(kNotNames, word) != std::end(kNotNames) ||
            std::ranges::any_of(word, [](char c) { return isDigit(c) || c == '.'; })) {
            cutShort = true;
            break;
        }
        words.push_back(word);
        text.remove_prefix(word.size());
        if (!text.starts_with(' ')) break;
    }
    // Several words that run on into others are a sentence, and the name its first word.
    if (words.size() > kMostWords || (cutShort && words.size() == kMostWords)) words.resize(1);
    std::string name;
    for (const std::string_view w : words) name += (name.empty() ? "" : " ") + std::string(w);
    return name.size() > 1 && name.size() <= kMostLetters ? name : "";
}

}  // namespace

std::string operatorCode(std::string_view remarks) {
    const std::string text = capitals(remarks);
    const std::string_view all = text;
    constexpr std::string_view kField = "OPR/";
    for (auto i = all.find(kField); i != std::string_view::npos; i = all.find(kField, i + 1)) {
        if (i > 0 && (isLetter(all[i - 1]) || isDigit(all[i - 1]))) continue;
        const std::string_view value = all.substr(i + kField.size());
        const std::string_view code = value.substr(0, value.find_first_of(" /"));
        if (code.size() == 3 && std::ranges::all_of(code, isLetter)) return std::string(code);
    }
    return "";
}

std::string wakeCategory(std::string_view aircraft) {
    const auto slash = aircraft.find('/');
    if (slash == std::string_view::npos) return "";
    const std::string_view rest = aircraft.substr(slash + 1);
    if (rest.empty() || std::string_view("LMHJ").find(rest.front()) == std::string_view::npos) return "";
    if (rest.size() > 1 && rest[1] != '-') return "";
    return std::string(rest.substr(0, 1));
}

std::string radioCallsign(std::string_view remarks) {
    const std::string text = capitals(remarks);
    const std::string_view all = text;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (i > 0 && (isLetter(all[i - 1]) || isDigit(all[i - 1]))) continue;
        for (const std::string_view marker : {"CALLSIGN", "CS", "RTF"}) {
            std::string_view rest = all.substr(i);
            if (!rest.starts_with(marker)) continue;
            rest.remove_prefix(marker.size());
            const auto between = rest.find_first_not_of(" /=-,:\"");
            if (between == 0 || between == std::string_view::npos) continue;
            rest.remove_prefix(between);
            if (rest.starts_with("IS ")) rest.remove_prefix(3);
            // Not always one: "CS RVR/550 RMK/CS/HOLIDAY".
            if (std::string name = nameAt(rest); !name.empty()) return name;
        }
    }
    return "";
}

std::variant<Plans, Failure> parsePlans(std::string_view text) {
    const json feed = json::parse(text, nullptr, false);
    if (feed.is_discarded()) return Failure{"the data isn't JSON"};
    const auto pilots = feed.is_object() ? feed.find("pilots") : feed.end();
    if (pilots == feed.end() || !pilots->is_array()) return Failure{"the data has no list of pilots"};
    Plans plans;
    for (const json& pilot : *pilots) {
        if (!pilot.is_object()) continue;
        const auto name = pilot.find("callsign");
        const auto plan = pilot.find("flight_plan");
        if (name == pilot.end() || !name->is_string() || plan == pilot.end() || !plan->is_object()) continue;
        const auto callsign = rig::Callsign::parse(name->get_ref<const std::string&>());
        if (!callsign) continue;
        const auto aircraft = plan->find("aircraft");
        const auto remarks = plan->find("remarks");
        std::string radio, flownBy;
        if (remarks != plan->end() && remarks->is_string()) {
            radio = radioCallsign(remarks->get_ref<const std::string&>());
            flownBy = operatorCode(remarks->get_ref<const std::string&>());
        }
        // Some give the code that the callsign starts with, which says nothing new.
        if (callsign->value().starts_with(radio)) radio.clear();
        plans[callsign->value()] = {.origin = code(*plan, "departure"),
                                    .destination = code(*plan, "arrival"),
                                    .aircraftType = code(*plan, "aircraft_short"),
                                    .radioCallsign = std::move(radio),
                                    .operatorCode = std::move(flownBy),
                                    .wake = aircraft != plan->end() && aircraft->is_string()
                                                ? wakeCategory(aircraft->get_ref<const std::string&>())
                                                : ""};
    }
    return plans;
}

Answer Lookup::answer(std::string_view callsign, Clock::time_point now) {
    wanted_ = false;
    if (callsign == foundFor_) return found_;
    const bool fresh = gotAt_ && now - *gotAt_ < kFreshFor;
    if (const auto i = plans_.find(callsign); fresh && i != plans_.end()) {
        foundFor_ = i->first;
        found_ = i->second;
        askedFor_.clear();
        return found_;
    }
    wanted_ = true;
    if (callsign != askedFor_) {
        askedFor_ = callsign;
        askedAt_ = now;
    }
    if (failure_) return *failure_;
    // Data that came since it was asked for still says there is no plan while newer data is on its way.
    if (gotAt_ && (fresh || *gotAt_ >= askedAt_)) return NoPlan{};
    return Looking{};
}

const Plan* Lookup::find(std::string_view callsign) const {
    const auto i = plans_.find(callsign);
    return i == plans_.end() ? nullptr : &i->second;
}

void Lookup::wantNear(Clock::time_point now) { nearWanted_ = !gotAt_ || now - *gotAt_ >= kFreshForNear; }

bool Lookup::due(Clock::time_point now) {
    const bool wanted = wanted_ || nearWanted_;
    wanted_ = nearWanted_ = false;
    if (!wanted || downloading_ || (startedAt_ && now - *startedAt_ < kRetryAfter)) return false;
    downloading_ = true;
    startedAt_ = now;
    return true;
}

void Lookup::downloaded(std::variant<std::string, Failure> body, Clock::time_point now) {
    downloading_ = false;
    failure_.reset();
    if (auto* f = std::get_if<Failure>(&body)) {
        failure_ = std::move(*f);
        return;
    }
    auto parsed = parsePlans(std::get<std::string>(body));
    if (auto* f = std::get_if<Failure>(&parsed)) {
        failure_ = std::move(*f);
        return;
    }
    plans_ = std::move(std::get<Plans>(parsed));
    gotAt_ = now;
}

}  // namespace spyglass::vatsim
