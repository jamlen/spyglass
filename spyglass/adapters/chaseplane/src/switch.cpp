#include "spyglass/chaseplane/switch.h"

#include <nlohmann/json.hpp>

namespace spyglass::chaseplane {

namespace {

using nlohmann::json;

constexpr const char* kGreeting = R"({"message":"api_connect","payload":{"client_name":"Spyglass"}})";

// ChasePlane sends the camera's state many times a second, and long lists of airports, views and traffic.
// Only the messages that may matter are worth parsing.
bool mayMatter(std::string_view message) {
    for (const std::string_view key : {R"("initialized")", R"("master_enabled")", R"("api_reply")"})
        if (message.find(key) != std::string_view::npos) return true;
    return false;
}

std::string textOf(const json& object, const char* key) {
    const auto at = object.find(key);
    return at != object.end() && at->is_string() ? at->get<std::string>() : std::string();
}

}  // namespace

Switch::Step Switch::step(bool wanted, std::optional<bool> connected,
                          const std::vector<std::string>& messages, Clock::time_point now) {
    Step out;
    if (const bool open = connected.value_or(false); open != connected_) {
        connected_ = open;
        greeted_ = false;
        on_.reset();
        // It may come back turned on.
        asked_ = Asked::No;
        if (open) out.send.emplace_back(kGreeting);
    }
    for (const auto& message : messages) hear(message, out);

    if (wanted != wanted_) {
        wanted_ = wanted;
        wantedAt_ = now;
        asked_ = Asked::No;
        ready_ = !wanted;
    }
    if (!wanted_) {
        if (ours_ && greeted_) {
            out.send.push_back(request(true));
            out.lines.emplace_back("ChasePlane is on again");
            ours_ = false;
        }
        return out;
    }
    if (asked_ == Asked::No && greeted_ && on_ == true) {
        out.send.push_back(request(false));
        out.lines.emplace_back("ChasePlane is turned off while Spyglass has the camera");
        asked_ = Asked::Waiting;
        askedAt_ = now;
        ours_ = true;
    }
    if (asked_ == Asked::Waiting && now - askedAt_ >= kPatience) {
        asked_ = Asked::Failed;
        out.errors.emplace_back("[CHASEPLANE-SILENT] ChasePlane didn't say that it turned off");
        out.lines.emplace_back("ChasePlane didn't answer: if the camera doesn't move, turn ChasePlane off");
    }
    if (!ready_) {
        // Unless it doesn't run, or is off already.
        if (connected == false || (greeted_ && on_ == false && asked_ == Asked::No))
            ready_ = true;
        else
            ready_ = mayTake(now);
    }
    return out;
}

bool Switch::mayTake(Clock::time_point now) const {
    switch (asked_) {
        case Asked::No:
            return now - wantedAt_ >= kPatience;
        case Asked::Waiting:
            return false;
        case Asked::Done:
            return now - askedAt_ >= kSettle;
        case Asked::Failed:
            return true;
    }
    return true;
}

std::vector<std::string> Switch::finish() {
    if (!ours_ || !greeted_) return {};
    ours_ = false;
    return {request(true)};
}

void Switch::hear(std::string_view text, Step& out) {
    if (!mayMatter(text)) return;
    const json message = json::parse(text, nullptr, false);
    if (!message.is_object()) {
        out.errors.emplace_back("[CHASEPLANE-MESSAGE] dropped a message that isn't a JSON object");
        return;
    }
    const auto kind = textOf(message, "message");
    if (kind == "initialized") {
        greeted_ = true;
        return;
    }
    if (kind == "api_reply") {
        if (asked_ != Asked::Waiting || textOf(message, "request_id") != offRequest_) return;
        const auto status = message.find("status");
        if (status != message.end() && *status == 200) {
            asked_ = Asked::Done;
            return;
        }
        asked_ = Asked::Failed;
        ours_ = false;
        out.errors.push_back("[CHASEPLANE-REFUSED] ChasePlane didn't turn off: " + textOf(message, "error"));
        out.lines.emplace_back("ChasePlane wouldn't turn off: turn it off yourself, then acquire again");
        return;
    }
    const auto payload = message.find("payload");
    if (payload == message.end() || !payload->is_object()) return;
    if (const auto on = payload->find("master_enabled"); on != payload->end() && on->is_boolean())
        isOn(on->get<bool>());
}

void Switch::isOn(bool on) {
    // Turned on again while Spyglass has the camera: the user did that, so it isn't Spyglass's to undo.
    if (on && on_ == false && asked_ == Asked::Done) ours_ = false;
    on_ = on;
    if (!on && asked_ == Asked::Waiting) asked_ = Asked::Done;
}

std::string Switch::request(bool on) {
    const auto id = "spyglass-" + std::to_string(++requests_);
    if (!on) offRequest_ = id;
    return json{{"message", "api_request"},
                {"request_id", id},
                {"command", "set_master_enabled"},
                {"payload", {{"enabled", on}}}}
        .dump();
}

}  // namespace spyglass::chaseplane
