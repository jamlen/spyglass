#include "stop_request.h"

#include <atomic>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <initializer_list>
#endif

namespace spyglass::app {

namespace {

std::atomic<bool> gStop{false};
static_assert(std::atomic<bool>::is_always_lock_free);  // or a signal handler couldn't set it

#ifdef _WIN32
// Windows calls this on a thread of its own. Once it returns from a close, or after about 5 s, Windows ends
// the process, so it waits for `main` to end it first.
BOOL WINAPI onControl(DWORD event) {
    gStop = true;
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) Sleep(INFINITE);
    return TRUE;
}
#else
extern "C" void onSignal(int) { gStop = true; }
#endif

}  // namespace

bool watchForStop() {
#ifdef _WIN32
    return SetConsoleCtrlHandler(onControl, TRUE) != 0;
#else
    struct sigaction action = {};
    action.sa_handler = onSignal;
    // A second one ends the app at once, in case it can't stop by itself.
    action.sa_flags = static_cast<int>(SA_RESETHAND | SA_RESTART);
    sigemptyset(&action.sa_mask);
    bool ok = true;
    for (const int signal : {SIGINT, SIGTERM, SIGHUP}) ok = sigaction(signal, &action, nullptr) == 0 && ok;
    return ok;
#endif
}

void requestStop() { gStop = true; }

bool stopRequested() { return gStop; }

}  // namespace spyglass::app
