#include "spyglass/link/link.h"

#include <nlohmann/json-schema.hpp>

#include "spyglass/protocol/schemas.h"

namespace spyglass::link {

namespace {

using nlohmann::json;
using nlohmann::json_schema::json_validator;

// Resolves the `$ref`s the message schemas use.
void loadReferenced(const nlohmann::json_uri& uri, json& schema) {
    if (uri.path().ends_with("browser-view.schema.json")) {
        schema = json::parse(protocol::schema::browserView);
        return;
    }
    if (uri.path().ends_with("label-flight.schema.json")) {
        schema = json::parse(protocol::schema::labelFlight);
        return;
    }
    if (uri.path().ends_with("view.schema.json")) {
        schema = json::parse(protocol::schema::view);
        return;
    }
    throw std::invalid_argument("[LINK-REF] no schema for " + uri.url());
}

json_validator validatorFor(const char* schema) {
    json_validator validator(loadReferenced);
    validator.set_root_schema(json::parse(schema));
    return validator;
}

// Built once, on first use; validate() doesn't change a validator, so sharing one is safe.
const json_validator& intentValidator() {
    static const json_validator validator = validatorFor(protocol::schema::intent);
    return validator;
}

const json_validator& stateValidator() {
    static const json_validator validator = validatorFor(protocol::schema::xplaneState);
    return validator;
}

const json_validator& labelsValidator() {
    static const json_validator validator = validatorFor(protocol::schema::xplaneLabels);
    return validator;
}

const json_validator& esRequestValidator() {
    static const json_validator validator = validatorFor(protocol::schema::esRequest);
    return validator;
}

const json_validator& esStatusValidator() {
    static const json_validator validator = validatorFor(protocol::schema::esStatus);
    return validator;
}

const json_validator& nearbyValidator() {
    static const json_validator validator = validatorFor(protocol::schema::xplaneNearby);
    return validator;
}

const json_validator& browserSelectionValidator() {
    static const json_validator validator = validatorFor(protocol::schema::browserSelection);
    return validator;
}

const json_validator& browserRequestValidator() {
    static const json_validator validator = validatorFor(protocol::schema::browserRequest);
    return validator;
}

const json_validator& uiRequestValidator() {
    static const json_validator validator = validatorFor(protocol::schema::uiRequest);
    return validator;
}

const json_validator& phoneHelloValidator() {
    static const json_validator validator = validatorFor(protocol::schema::phoneHello);
    return validator;
}

const json_validator& deckRequestValidator() {
    static const json_validator validator = validatorFor(protocol::schema::deckRequest);
    return validator;
}

const json_validator& savedViewsValidator() {
    static const json_validator validator = validatorFor(protocol::schema::savedViews);
    return validator;
}

template <class T>
Parsed<T> parse(std::string_view datagram, const json_validator& validator,
                std::size_t largest = kMaxDatagram) {
    if (datagram.size() > largest)
        return LinkError{ParseError::TooLarge, std::to_string(datagram.size()) + " bytes"};
    const json j = json::parse(datagram, nullptr, false);
    if (j.is_discarded()) return LinkError{ParseError::NotJson, std::string(datagram.substr(0, 80))};
    // Checked before the schema, whose `const` would report a mismatch as just another schema error.
    if (j.is_object() && j.contains("v") && j["v"] != kVersion)
        return LinkError{ParseError::Version, "v " + j["v"].dump()};
    try {
        validator.validate(j);
    } catch (const std::exception& e) {
        return LinkError{ParseError::Schema, e.what()};
    }
    return j.get<T>();
}

// The message's `type`; null when it is too large, which isn't read even for that, or isn't JSON.
json typeOf(std::string_view message) {
    const json j = message.size() > kMaxDatagram ? json() : json::parse(message, nullptr, false);
    return j.is_object() ? j.value("type", json()) : json();
}

// `parsed` as one of several messages.
template <class Any, class T>
Parsed<Any> widened(Parsed<T> parsed) {
    if (auto* error = std::get_if<LinkError>(&parsed)) return std::move(*error);
    return Any{std::get<0>(std::move(parsed))};
}

}  // namespace

const char* errorId(ParseError error) {
    switch (error) {
        case ParseError::TooLarge:
            return "[LINK-SIZE]";
        case ParseError::NotJson:
            return "[LINK-JSON]";
        case ParseError::Version:
            return "[LINK-VERSION]";
        case ParseError::Schema:
            return "[LINK-SCHEMA]";
    }
    return "[LINK-UNKNOWN]";
}

Parsed<protocol::Intent> parseIntent(std::string_view datagram) {
    return parse<protocol::Intent>(datagram, intentValidator());
}

Parsed<ToXplane> parseToXplane(std::string_view datagram) {
    if (typeOf(datagram) == "xplaneLabels")
        return widened<ToXplane>(parse<protocol::XplaneLabels>(datagram, labelsValidator()));
    return widened<ToXplane>(parseIntent(datagram));
}

Parsed<protocol::XplaneState> parseXplaneState(std::string_view datagram) {
    return parse<protocol::XplaneState>(datagram, stateValidator());
}

Parsed<FromXplane> parseFromXplane(std::string_view datagram) {
    if (typeOf(datagram) == "xplaneNearby")
        return widened<FromXplane>(parse<protocol::XplaneNearby>(datagram, nearbyValidator()));
    return widened<FromXplane>(parseXplaneState(datagram));
}

Parsed<protocol::EsRequest> parseEsRequest(std::string_view datagram) {
    return parse<protocol::EsRequest>(datagram, esRequestValidator());
}

Parsed<protocol::EsStatus> parseEsStatus(std::string_view datagram) {
    return parse<protocol::EsStatus>(datagram, esStatusValidator());
}

Parsed<protocol::UiRequest> parseUiRequest(std::string_view message) {
    return parse<protocol::UiRequest>(message, uiRequestValidator());
}

Parsed<protocol::PhoneHello> parsePhoneHello(std::string_view message) {
    return parse<protocol::PhoneHello>(message, phoneHelloValidator());
}

Parsed<protocol::DeckRequest> parseDeckRequest(std::string_view message) {
    return parse<protocol::DeckRequest>(message, deckRequestValidator());
}

Parsed<FromBrowser> parseFromBrowser(std::string_view message) {
    if (typeOf(message) == "browserRequest")
        return widened<FromBrowser>(parse<protocol::BrowserRequest>(message, browserRequestValidator()));
    return widened<FromBrowser>(parse<protocol::BrowserSelection>(message, browserSelectionValidator()));
}

Parsed<protocol::SavedViews> parseSavedViews(std::string_view text) {
    return parse<protocol::SavedViews>(text, savedViewsValidator(), kMaxSavedViews);
}

std::string encode(const protocol::Intent& message) { return json(message).dump(); }

std::string encode(const protocol::XplaneState& message) { return json(message).dump(); }

std::string encode(const protocol::XplaneNearby& message) { return json(message).dump(); }

std::string encode(const protocol::XplaneLabels& message) { return json(message).dump(); }

std::string encode(const protocol::EsRequest& message) { return json(message).dump(); }

std::string encode(const protocol::EsStatus& message) { return json(message).dump(); }

std::string encode(const protocol::BrowserStatus& message) { return json(message).dump(); }

std::string encode(const protocol::DeckStatus& message) { return json(message).dump(); }

std::string encode(const protocol::PhoneWelcome& message) { return json(message).dump(); }

std::string encode(const protocol::UiState& message) {
    return json(message).dump(-1, ' ', false, json::error_handler_t::replace);
}

std::string encode(const protocol::UiLog& message) {
    return json(message).dump(-1, ' ', false, json::error_handler_t::replace);
}

std::string encode(const protocol::SavedViews& saved) { return json(saved).dump(); }

}  // namespace spyglass::link
