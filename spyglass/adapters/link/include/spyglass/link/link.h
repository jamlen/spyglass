#pragma once

#include <string>
#include <string_view>
#include <variant>

#include "spyglass/protocol/messages.h"
#include "spyglass/protocol/schemas.h"

/// The boundary of the app's links to the X-Plane plugin (ADR 0011), the EuroScope plugin (ADR 0013) and the
/// browser extension (ADR 0014): every datagram, or WebSocket message, is parsed and checked against the
/// schema here, on both sides, and nothing past it sees unchecked JSON. The app's saved views are read
/// through here too.
namespace spyglass::link {

/// The protocol major version both sides speak (ADR 0002 rule 5).
inline constexpr int kVersion = protocol::schema::kLinkVersion;

/// The largest datagram either side accepts (ADR 0002 rule 2).
inline constexpr std::size_t kMaxDatagram = 8 * 1024;

/// The largest saved views text read: over what the most views allowed take (500 airports with 100 each).
inline constexpr std::size_t kMaxSavedViews = 16 * 1024 * 1024;

/// Why a datagram was dropped.
enum class ParseError {
    /// Over `kMaxDatagram`, or `kMaxSavedViews` for saved views.
    TooLarge,
    /// Not JSON.
    NotJson,
    /// A `v` other than `kVersion`: the other side needs updating, which the user must be told.
    Version,
    /// JSON that fails the message's schema.
    Schema,
};

/// The log id for `error`, such as `[LINK-SCHEMA]`.
const char* errorId(ParseError error);

/// A dropped datagram: why, and the detail to log.
struct LinkError {
    /// Why it was dropped.
    ParseError error;
    /// What was wrong, for the log.
    std::string detail;
};

/// A message, or why the datagram was dropped.
template <class T>
using Parsed = std::variant<T, LinkError>;

/// An `intent` datagram, as the plugin receives it.
Parsed<protocol::Intent> parseIntent(std::string_view datagram);

/// What the app sends the X-Plane plugin: what the camera should do, or the labels to draw (ADR 0015 rule
/// 15).
using ToXplane = std::variant<protocol::Intent, protocol::XplaneLabels>;

/// A datagram from the app, by its `type`, as the X-Plane plugin receives it.
Parsed<ToXplane> parseToXplane(std::string_view datagram);

/// An `xplaneState` datagram, as the app receives it.
Parsed<protocol::XplaneState> parseXplaneState(std::string_view datagram);

/// What the X-Plane plugin sends the app.
using FromXplane = std::variant<protocol::XplaneState, protocol::XplaneNearby>;

/// A datagram from the X-Plane plugin, by its `type`, as the app receives it.
Parsed<FromXplane> parseFromXplane(std::string_view datagram);

/// An `esRequest` datagram, as the app receives it from the EuroScope plugin (ADR 0013).
Parsed<protocol::EsRequest> parseEsRequest(std::string_view datagram);

/// An `esStatus` datagram, as the EuroScope plugin receives it (ADR 0013).
Parsed<protocol::EsStatus> parseEsStatus(std::string_view datagram);

/// What the browser extension sends: its selection, or a setting to change (ADR 0014).
using FromBrowser = std::variant<protocol::BrowserSelection, protocol::BrowserRequest>;

/// A request from Spyglass's window (ADR 0021).
Parsed<protocol::UiRequest> parseUiRequest(std::string_view message);

/// A phone's or tablet's first message (ADR 0024).
Parsed<protocol::PhoneHello> parsePhoneHello(std::string_view message);

/// A message from the Stream Deck plugin, as the app receives it (ADR 0022).
Parsed<protocol::DeckRequest> parseDeckRequest(std::string_view message);

/// A message from the browser extension, by its `type`, as the app receives it.
Parsed<FromBrowser> parseFromBrowser(std::string_view message);

/// The views saved by the app, checked against the saved-views schema.
Parsed<protocol::SavedViews> parseSavedViews(std::string_view text);

/// `message` as a datagram.
std::string encode(const protocol::Intent& message);

/// `message` as a datagram.
std::string encode(const protocol::XplaneState& message);
/// The same, for `xplaneNearby`.
std::string encode(const protocol::XplaneNearby& message);

/// `message` as a datagram.
std::string encode(const protocol::XplaneLabels& message);

/// `message` as a datagram.
std::string encode(const protocol::EsRequest& message);

/// `message` as a datagram.
std::string encode(const protocol::EsStatus& message);

/// `message` as WebSocket text.
std::string encode(const protocol::BrowserStatus& message);
std::string encode(const protocol::DeckStatus& message);
std::string encode(const protocol::PhoneWelcome& message);
/// For the window. Text that isn't UTF-8, such as an accent typed in the terminal on Windows, comes with
/// marks in its place.
std::string encode(const protocol::UiState& message);
std::string encode(const protocol::UiLog& message);

/// `saved` as JSON, as `parseSavedViews` reads it.
std::string encode(const protocol::SavedViews& saved);

}  // namespace spyglass::link
