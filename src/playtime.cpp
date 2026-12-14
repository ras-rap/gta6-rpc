#include "playtime.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>

#include "config.h"

void PlayClock::Begin(const std::wstring& path, int64_t nowMs) {
    path_ = path;
    startMs_ = nowMs;
    lastWriteMs_ = nowMs;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    char text[64] = {};
    DWORD got = 0;
    ReadFile(file, text, sizeof text - 1, &got, nullptr);
    CloseHandle(file);
    stored_ = _strtoi64(text, nullptr, 10);
    if (stored_ < 0) stored_ = 0;
}

int64_t PlayClock::Seconds(int64_t nowMs) const {
    if (!startMs_ || nowMs <= startMs_) return stored_;
    return stored_ + (nowMs - startMs_) / 1000;
}

void PlayClock::Checkpoint(int64_t nowMs) {
    if (!path_.empty() && nowMs - lastWriteMs_ >= 60000) Write(Seconds(nowMs));
}

void PlayClock::Save(int64_t nowMs) {
    if (!path_.empty()) Write(Seconds(nowMs));
}

void PlayClock::Write(int64_t total) {
    lastWriteMs_ = startMs_ ? startMs_ + total * 1000 : 0;  // the next checkpoint is a minute after this one
    HANDLE file = CreateFileW(path_.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    char text[32];
    int length = snprintf(text, sizeof text, "%lld\n", static_cast<long long>(total));
    DWORD wrote = 0;
    WriteFile(file, text, static_cast<DWORD>(length), &wrote, nullptr);
    CloseHandle(file);
}

std::string FormatPlaytime(int64_t seconds) {
    if (seconds < 0) seconds = 0;
    const int64_t hours = seconds / 3600;
    const int64_t minutes = (seconds % 3600) / 60;
    char text[32];
    if (hours > 0)
        snprintf(text, sizeof text, minutes ? "%lldh %lldm" : "%lldh", static_cast<long long>(hours),
                 static_cast<long long>(minutes));
    else
        snprintf(text, sizeof text, "%lldm", static_cast<long long>(minutes));
    return text;
}
