#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace spyglass::websocket {

/// What a browser asks a web server for.
struct Request {
    /// Such as `/ws`, without what follows a `?`.
    std::string path;
    /// Its `Host` header: the address and port it was typed.
    std::string host;
};

/// The request in `head`, everything before the empty line. Nothing if it isn't a GET over HTTP/1.1.
std::optional<Request> parseRequest(std::string_view head);

}  // namespace spyglass::websocket
