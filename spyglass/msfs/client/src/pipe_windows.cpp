// SPDX-License-Identifier: LGPL-3.0-or-later
// Part of a port of node-simconnect (https://github.com/EvenAR/node-simconnect); see ../README.md.
#include <windows.h>

#include <array>
#include <deque>

#include "connection.h"

namespace spyglass::msfs::client {

namespace {

constexpr wchar_t kPipe[] = LR"(\\.\pipe\Microsoft Flight Simulator\SimConnect)";
/// MSFS has stopped reading once this much waits for it.
constexpr std::size_t kMaxWaiting = 4 * 1024 * 1024;
constexpr ULONGLONG kCloseWaitMs = 500;

/// One read and one write are under way at a time; Windows finishes them while Spyglass carries on.
class Pipe final : public Transport {
  public:
    explicit Pipe(HANDLE handle) : handle_(handle) {
        read_.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        write_.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }

    ~Pipe() override {
        // The last call gives the camera back, so it has to get there.
        const ULONGLONG until = GetTickCount64() + kCloseWaitMs;
        while (pump() && writing_ && GetTickCount64() < until) WaitForSingleObject(write_.hEvent, 10);
        // Windows may still be using the buffers until the cancelled read and write have ended.
        CancelIoEx(handle_, nullptr);
        DWORD bytes = 0;
        if (reading_) GetOverlappedResult(handle_, &read_, &bytes, TRUE);
        if (writing_) GetOverlappedResult(handle_, &write_, &bytes, TRUE);
        CloseHandle(handle_);
        CloseHandle(read_.hEvent);
        CloseHandle(write_.hEvent);
    }

    Pipe(const Pipe&) = delete;
    Pipe& operator=(const Pipe&) = delete;

    bool send(Bytes packet) override {
        waitingBytes_ += packet.size();
        waiting_.push_back(std::move(packet));
        if (waitingBytes_ > kMaxWaiting) gone_ = true;
        return pump();
    }

    bool receive(Messages& into) override {
        pump();
        while (!gone_) {
            if (!reading_) {
                if (!ReadFile(handle_, arrived_.data(), static_cast<DWORD>(arrived_.size()), nullptr,
                              &read_) &&
                    GetLastError() != ERROR_IO_PENDING) {
                    gone_ = true;
                    break;
                }
                reading_ = true;
            }
            DWORD bytes = 0;
            if (!finished(read_, reading_, bytes)) break;
            into.add(std::span(arrived_).first(bytes));
        }
        return !gone_;
    }

  private:
    /// Whether `io` has ended, having carried `bytes`. A failure means the pipe has gone.
    bool finished(OVERLAPPED& io, bool& underWay, DWORD& bytes) {
        if (GetOverlappedResult(handle_, &io, &bytes, FALSE)) {
            underWay = false;
            return true;
        }
        if (GetLastError() != ERROR_IO_INCOMPLETE) {
            underWay = false;
            gone_ = true;
        }
        return false;
    }

    /// Starts each waiting packet once the one before it is written. False once the pipe has gone.
    bool pump() {
        while (!gone_) {
            if (writing_) {
                DWORD bytes = 0;
                if (!finished(write_, writing_, bytes)) break;
                waitingBytes_ -= waiting_.front().size();
                waiting_.pop_front();
            }
            if (waiting_.empty()) break;
            // One packet to a write: MSFS's pipe may take each write as a message.
            const Bytes& packet = waiting_.front();
            if (!WriteFile(handle_, packet.data(), static_cast<DWORD>(packet.size()), nullptr, &write_) &&
                GetLastError() != ERROR_IO_PENDING) {
                gone_ = true;
                break;
            }
            writing_ = true;
        }
        return !gone_;
    }

    HANDLE handle_;
    OVERLAPPED read_{};
    OVERLAPPED write_{};
    bool reading_ = false;
    bool writing_ = false;
    bool gone_ = false;
    std::array<std::byte, 65536> arrived_{};
    std::deque<Bytes> waiting_;
    std::size_t waitingBytes_ = 0;
};

}  // namespace

std::unique_ptr<Transport> openPipe() {
    const HANDLE handle = CreateFileW(kPipe, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_OVERLAPPED, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return nullptr;
    return std::make_unique<Pipe>(handle);
}

}  // namespace spyglass::msfs::client
