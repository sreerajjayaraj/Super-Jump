#include "SessionLog.h"
#include "ModVersion.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>
#include <map>
#include <vector>

namespace superjump {
namespace {
using Path = std::filesystem::path;
using Clock = std::chrono::steady_clock;
constexpr std::size_t fileLimit = 5 * 1024 * 1024;
constexpr std::size_t queueLimit = 256;


std::string Timestamp() {
    SYSTEMTIME utc{}, local{};
    FILETIME utcFile{}, localFile{};
    GetSystemTime(&utc);
    if (!SystemTimeToTzSpecificLocalTimeEx(nullptr, &utc, &local)) local = utc;
    SystemTimeToFileTime(&utc, &utcFile);
    SystemTimeToFileTime(&local, &localFile);
    const auto value = [](FILETIME ft) {
        return (static_cast<long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    };
    const auto offset = (value(localFile) - value(utcFile)) / 600000000;
    const auto minutes = offset < 0 ? -offset : offset;
    char buffer[48]{};
    std::snprintf(buffer, sizeof(buffer), "%04u-%02u-%02uT%02u:%02u:%02u.%03u%c%02lld:%02lld",
        unsigned(local.wYear), unsigned(local.wMonth), unsigned(local.wDay), unsigned(local.wHour),
        unsigned(local.wMinute), unsigned(local.wSecond), unsigned(local.wMilliseconds),
        offset < 0 ? '-' : '+', minutes / 60, minutes % 60);
    return buffer;
}

Path Segment(const Path& dir, const std::wstring& family, unsigned index) {
    return dir / (family + (index ? L".0" + std::to_wstring(index) : L"") + L".log");
}

std::wstring LeaseName(const Path& folder, const std::wstring& family) {
    const auto key = (folder / family).wstring();
    std::uint64_t hash = 14695981039346656037ULL;
    for (wchar_t c : key) {
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        hash = (hash ^ c) * 1099511628211ULL;
    }
    return L"Local\\SuperJumpThirdPalm.Log." + std::to_wstring(hash);
}

bool Missing(DWORD error) {
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

void PrunePidFamilies(const Path& folder, const std::wstring& stem, const std::wstring& active) {
    const auto prefix = stem + L".";
    std::error_code ec;
    std::map<std::wstring, std::filesystem::file_time_type> families;
    std::filesystem::directory_iterator it(folder, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        const auto name = it->path().filename().wstring();
        if (!name.starts_with(prefix) || !name.ends_with(L".log")) continue;
        const auto extension = name.find(L'.', prefix.size());
        if (extension == std::wstring::npos || extension == prefix.size()) continue;
        const auto pid = std::wstring_view(name).substr(prefix.size(), extension - prefix.size());
        if (pid.size() > 10 || !std::ranges::all_of(pid, [](wchar_t c) { return c >= L'0' && c <= L'9'; }))
            continue;
        const auto tail = std::wstring_view(name).substr(extension);
        if (tail != L".log" && tail != L".01.log" && tail != L".02.log" && tail != L".03.log") continue;
        const auto attribute = GetFileAttributesW(it->path().c_str());
        if (attribute == INVALID_FILE_ATTRIBUTES ||
            (attribute & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) continue;
        const auto family = name.substr(0, extension);
        if (family == active) continue;
        std::error_code fileError;
        const auto written = it->last_write_time(fileError);
        if (fileError) continue;
        const auto [found, first] = families.try_emplace(family, written);
        if (!first && written > found->second) found->second = written;
    }
    if (ec) return;
    using Family = std::pair<std::wstring, std::filesystem::file_time_type>;
    std::vector<Family> sorted(families.begin(), families.end());
    std::ranges::sort(sorted, [](const auto& left, const auto& right) { return left.second > right.second; });
    constexpr std::size_t maxHistory = 8;
    for (std::size_t i = maxHistory; i < sorted.size(); ++i) {
        const auto& family = sorted[i].first;
        const auto lock = CreateMutexW(nullptr, FALSE, LeaseName(folder, family).c_str());
        if (!lock) continue;
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            for (unsigned history = 0; history <= 3; ++history)
                DeleteFileW(Segment(folder, family, history).c_str());
        CloseHandle(lock);
    }
}

} // namespace

struct SessionLog::State {
    struct Line { LogLevel level; std::string text; };
    Path folder;
    std::wstring family;
    std::string sid;
    HANDLE lease{};
    HANDLE file{INVALID_HANDLE_VALUE};
    std::size_t bytes{};
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<Line> queue;
    std::thread writer;
    bool stop{};
    std::size_t dropped{};

    ~State() {
        if (writer.joinable()) writer.join();
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        if (lease) CloseHandle(lease);
    }

    std::string Format(LogLevel level, std::string_view component, std::string_view event,
                       std::string_view fields) const {
        const auto severity = level == LogLevel::Info ? "INFO" : level == LogLevel::Warn ? "WARN" : "ERROR";
        auto line = "[" + Timestamp() + "] [" + severity + "] [";
        line += component;
        line += "] sid=" + sid + " event=";
        line += event;
        if (!fields.empty()) { line += ' '; line += fields; }
        line += '\n';
        return line;
    }

    bool Own(const std::wstring& name) {
        const auto lock = CreateMutexW(nullptr, FALSE, LeaseName(folder, name).c_str());
        if (!lock) return false;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(lock);
            SetLastError(ERROR_ALREADY_EXISTS);
            return false;
        }
        lease = lock;
        family = name;
        return true;
    }

    bool Rotate() {
        for (unsigned index = 3; index > 0; --index) {
            const auto from = Segment(folder, family, index - 1);
            const auto to = Segment(folder, family, index);
            if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) &&
                !Missing(GetLastError())) return false;
        }
        const auto active = Segment(folder, family, 0);
        file = CreateFileW(active.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
        bytes = 0;
        return file != INVALID_HANDLE_VALUE;
    }

    bool Write(const std::string& line) {
        if (line.size() > fileLimit) return false;
        if (bytes + line.size() > fileLimit) {
            if (!FlushFileBuffers(file)) return false;
            CloseHandle(file);
            file = INVALID_HANDLE_VALUE;
            if (!Rotate()) return false;
        }
        DWORD written{};
        if (!WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr) ||
            written != line.size()) return false;
        bytes += written;
        return true;
    }

    void Run() noexcept {
        try {
            auto flushAt = Clock::now() + std::chrono::seconds(3);
            for (;;) {
                std::deque<Line> batch;
                std::size_t lost{};
                {
                    std::unique_lock lock(mutex);
                    wake.wait_until(lock, flushAt, [&] { return stop || !queue.empty(); });
                    if (stop && queue.empty()) break;
                    batch.swap(queue);
                    lost = dropped;
                    dropped = 0;
                }
                bool critical = false;
                for (const auto& line : batch) {
                    if (file == INVALID_HANDLE_VALUE) break;
                    if (!Write(line.text)) { Suspend(); break; }
                    critical |= line.level == LogLevel::Error;
                }
                if (file != INVALID_HANDLE_VALUE && lost &&
                    !Write(Format(LogLevel::Warn, "logger", "EVENTS_DROPPED", "count=" + std::to_string(lost))))
                    Suspend();
                if (Clock::now() >= flushAt || critical) {
                    if (file != INVALID_HANDLE_VALUE && !FlushFileBuffers(file)) Suspend();
                    flushAt = Clock::now() + std::chrono::seconds(3);
                }
            }
            if (file != INVALID_HANDLE_VALUE) FlushFileBuffers(file);
        } catch (...) {
            Suspend();
        }
    }

    void Suspend() noexcept {
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
    }
};

SessionLog::SessionLog() = default;
SessionLog::~SessionLog() { Close(); }

void SessionLog::Start(const Path& module) noexcept {
    try {
        state_ = std::make_unique<State>();
        auto& s = *state_;
        const auto parent = module.parent_path();
        const auto stem = module.stem().wstring();
        s.folder = parent / L"logs";
        const auto pid = GetCurrentProcessId();
        FILETIME utc{};
        GetSystemTimePreciseAsFileTime(&utc);
        s.sid = std::to_string(pid) + "-" + std::to_string(utc.dwHighDateTime) + "-" + std::to_string(utc.dwLowDateTime);
        std::error_code ec;
        std::filesystem::create_directory(s.folder, ec);
        if (ec || (!s.Own(stem) && (GetLastError() != ERROR_ALREADY_EXISTS ||
                                    !s.Own(stem + L"." + std::to_wstring(pid)))) || !s.Rotate()) return;
        s.writer = std::thread([&s] { s.Run(); });
        Emit(LogLevel::Info, "startup", "SESSION_STARTED",
             "mod=SuperJump_ThirdPalm-cdal mod_version=" SUPERJUMP_VERSION_TEXT
             " pid=" + std::to_string(pid));

        PrunePidFamilies(s.folder, stem, s.family);
    } catch (...) {
        // A failed logger startup leaves the game path available.
    }
}

void SessionLog::Emit(LogLevel level, std::string_view component, std::string_view event,
                      std::string_view fields) noexcept {
    if (!state_ || !state_->writer.joinable()) return;
    try {
        auto& s = *state_;
        auto message = s.Format(level, component, event, fields);
        std::lock_guard lock(s.mutex);
        if (level != LogLevel::Error && s.queue.size() >= queueLimit - 16) { ++s.dropped; return; }
        if (s.queue.size() == queueLimit) {
            const auto replace = std::ranges::find_if(s.queue, [](const State::Line& line) {
                return line.level != LogLevel::Error;
            });
            ++s.dropped;
            if (replace == s.queue.end()) return;
            s.queue.erase(replace);
        }
        s.queue.push_back({level, std::move(message)});
        s.wake.notify_one();
    } catch (...) {}
}

void SessionLog::Close() noexcept {
    if (!state_ || !state_->writer.joinable()) return;
    {
        std::lock_guard lock(state_->mutex);
        state_->stop = true;
    }
    state_->wake.notify_one();
    state_->writer.join();
    state_.reset();
}

} // namespace superjump
