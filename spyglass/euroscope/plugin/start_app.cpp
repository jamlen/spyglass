#include "start_app.h"

#include <windows.h>

#include <optional>

namespace spyglass::euroscope {

namespace {

// The app's folder, as the installer records it (ADR 0016 rule 6).
std::optional<std::wstring> installedFolder() {
    wchar_t folder[MAX_PATH];
    DWORD bytes = sizeof folder;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Spyglass", L"AppDir", RRF_RT_REG_SZ, nullptr, folder,
                     &bytes) != ERROR_SUCCESS)
        return std::nullopt;
    return folder;
}

std::string utf8(const std::wstring& text) {
    const int length = static_cast<int>(text.size());
    std::string out(static_cast<std::size_t>(length) * 3, '\0');
    const int written = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, out.data(),
                                            static_cast<int>(out.size()), nullptr, nullptr);
    out.resize(static_cast<std::size_t>(written));
    return out;
}

}  // namespace

StartResult startInstalledApp() {
    const auto folder = installedFolder();
    if (!folder) return NotInstalled{};
    const std::wstring path = *folder + L"\\spyglass.exe";
    // With EuroScope's process id, the app closes when EuroScope does.
    std::wstring commandLine = L"\"" + path + L"\" --euroscope=" + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_SHOWMINNOACTIVE;
    PROCESS_INFORMATION process{};
    // No inherited handles: the app would hold the plugin's socket open after EuroScope closes.
    if (!CreateProcessW(path.c_str(), commandLine.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
                        nullptr, folder->c_str(), &startup, &process))
        return StartFailed{utf8(path), GetLastError()};
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return Started{};
}

}  // namespace spyglass::euroscope
