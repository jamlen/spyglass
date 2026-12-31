#include "spyglass/vatsim/download.h"

#include <windows.h>

// winhttp.h needs windows.h first.
#include <winhttp.h>

#include <exception>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace spyglass::vatsim {

namespace {

using Body = std::variant<std::string, Failure>;

constexpr const wchar_t* kHost = L"data.vatsim.net";
constexpr const wchar_t* kPath = L"/v3/vatsim-data.json";
constexpr int kTimeoutMs = 10'000;
// The feed is about 2 MB; far more isn't it.
constexpr std::size_t kMostBytes = 32 * 1024 * 1024;

struct CloseInternet {
    void operator()(void* h) const { WinHttpCloseHandle(h); }
};
using Internet = std::unique_ptr<void, CloseInternet>;

Failure failed(const char* what) {
    return {std::string(what) + " failed: error " + std::to_string(GetLastError())};
}

Body get() {
    const Internet session(WinHttpOpen(L"Spyglass", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) return failed("WinHttpOpen");
    WinHttpSetTimeouts(session.get(), kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
    // Compressed, the feed is a quarter of the size. Without it, it still comes.
    DWORD decompress = WINHTTP_DECOMPRESSION_FLAG_ALL;
    WinHttpSetOption(session.get(), WINHTTP_OPTION_DECOMPRESSION, &decompress, sizeof decompress);
    const Internet connection(WinHttpConnect(session.get(), kHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connection) return failed("WinHttpConnect");
    const Internet request(WinHttpOpenRequest(connection.get(), L"GET", kPath, nullptr, WINHTTP_NO_REFERER,
                                              WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!request) return failed("WinHttpOpenRequest");
    if (!WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0,
                            0) ||
        !WinHttpReceiveResponse(request.get(), nullptr))
        return failed("the connection to data.vatsim.net");
    DWORD status = 0, size = sizeof status;
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX))
        return failed("WinHttpQueryHeaders");
    if (status != HTTP_STATUS_OK) return Failure{"data.vatsim.net answered HTTP " + std::to_string(status)};

    std::string body;
    char part[16 * 1024];
    for (;;) {
        DWORD n = 0;
        if (!WinHttpReadData(request.get(), part, sizeof part, &n)) return failed("reading the data");
        if (n == 0) return body;
        if (body.size() + n > kMostBytes) return Failure{"the data is too large"};
        body.append(part, n);
    }
}

}  // namespace

struct Download::Shared {
    std::mutex mutex;
    bool running = false;
    std::optional<std::variant<Plans, Failure>> plans;
};

Download::Download() : shared_(std::make_shared<Shared>()) {}

void Download::start() {
    {
        const std::lock_guard lock(shared_->mutex);
        if (shared_->running) return;
        shared_->running = true;
    }
    std::thread([shared = shared_] {
        std::variant<Plans, Failure> plans;
        try {
            const Body body = get();
            if (const auto* failure = std::get_if<Failure>(&body))
                plans = *failure;
            else
                plans = parsePlans(std::get<std::string>(body));
        } catch (const std::exception& e) {
            plans = Failure{e.what()};
        }
        const std::lock_guard lock(shared->mutex);
        shared->plans = std::move(plans);
        shared->running = false;
    }).detach();
}

std::optional<std::variant<Plans, Failure>> Download::finished() {
    const std::lock_guard lock(shared_->mutex);
    return std::exchange(shared_->plans, std::nullopt);
}

}  // namespace spyglass::vatsim
