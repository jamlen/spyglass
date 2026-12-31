#include "spyglass/websocket/request.h"

#include "headers.h"

namespace spyglass::websocket {

std::optional<Request> parseRequest(std::string_view head) {
    constexpr std::string_view kGet = "GET ", kVersion = " HTTP/1.1";
    const auto end = head.find("\r\n");
    const std::string_view line = head.substr(0, end);
    const auto headers =
        parseHeaders(end == std::string_view::npos ? std::string_view{} : head.substr(end + 2));
    if (!headers || !line.starts_with(kGet) || !line.ends_with(kVersion) ||
        line.size() < kGet.size() + kVersion.size())
        return std::nullopt;
    const auto target = line.substr(kGet.size(), line.size() - kGet.size() - kVersion.size());
    return Request{.path = std::string(target.substr(0, target.find('?'))),
                   .host = std::string(valueOf(*headers, "host"))};
}

}  // namespace spyglass::websocket
