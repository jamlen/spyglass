#include "process.h"

#include <spdlog/spdlog.h>

#ifdef _WIN32
#include <windows.h>

#include <memory>
#else
#include <signal.h>

#include <cerrno>
#endif

namespace spyglass::app {

std::function<bool()> watchProcess(std::uint32_t id, spdlog::logger& log) {
#ifdef _WIN32
    // While the handle is open, Windows gives the id to no other process.
    const std::shared_ptr<void> process(OpenProcess(SYNCHRONIZE, FALSE, id), [](HANDLE handle) {
        if (handle) CloseHandle(handle);
    });
    if (process) return [process] { return WaitForSingleObject(process.get(), 0) == WAIT_OBJECT_0; };
    const DWORD error = GetLastError();
    if (error == ERROR_INVALID_PARAMETER) return [] { return true; };  // it has already ended
    log.error("[APP-ES-WATCH] can't watch EuroScope's process {}, error {}: Spyglass will stay open", id,
              error);
    return [] { return false; };
#else
    static_cast<void>(log);
    return [id] { return kill(static_cast<pid_t>(id), 0) != 0 && errno == ESRCH; };
#endif
}

}  // namespace spyglass::app
