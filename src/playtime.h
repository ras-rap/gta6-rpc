#pragma once

#include <string>

// Time played with the plugin loaded, kept across sessions in a file beside GTA6RPC.ini. The game exposes no playtime
// of its own to scripts, so this counts what the plugin has seen, from the moment it was first installed.
class PlayClock {
public:
    void Begin(const std::wstring& path, int64_t nowMs);
    int64_t Seconds(int64_t nowMs) const;  // stored total plus this session so far
    void Checkpoint(int64_t nowMs);        // writes at most once a minute
    void Save(int64_t nowMs);

private:
    void Write(int64_t total);

    std::wstring path_;
    int64_t stored_ = 0;
    int64_t startMs_ = 0;
    int64_t lastWriteMs_ = 0;
};

// "12h 41m", "3h", "47m": what a Discord card has room for.
std::string FormatPlaytime(int64_t seconds);
