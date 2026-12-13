#pragma once

#include <windows.h>
#include <cstdint>
#include <mutex>
#include <string>

// The part of a Discord activity this plugin fills in. Empty text fields are left out of the frame.
struct Activity {
    std::string details;
    std::string state;
    std::string largeImage;
    std::string smallImage;
    std::string buttonLabel;  // one link button, used for the layer's page
    std::string buttonUrl;
    int64_t startMs = 0;  // session start, epoch milliseconds; 0 shows no elapsed time
};

// A Discord IPC client for the local Discord client: connects to \\.\pipe\discord-ipc-0..9, handshakes, and keeps
// one SET_ACTIVITY alive. Runs on its own thread, so a missing or slow Discord never stalls the game.
class DiscordRpc {
public:
    ~DiscordRpc();

    void Start(const std::string& clientId, int refreshSeconds);
    void Stop();
    void Set(const Activity& activity);  // any thread

private:
    void Run();
    bool Connect();
    void Disconnect();
    bool Handshake();
    void Loop();
    void SendActivity();
    bool SendFrame(int op, const std::string& json);
    bool ReadSome(DWORD timeoutMs, std::string* error);
    std::string ActivityJson(const Activity& activity) const;

    std::string clientId_;
    int refreshMs_ = 15000;

    HANDLE thread_ = nullptr;
    HANDLE stopEvent_ = nullptr;
    HANDLE readEvent_ = nullptr;
    HANDLE writeEvent_ = nullptr;
    HANDLE pipe_ = INVALID_HANDLE_VALUE;

    std::string incoming_;
    OVERLAPPED readOverlapped_ = {};
    char readBuffer_[4096] = {};
    bool readPending_ = false;
    std::mutex lock_;
    Activity pending_;
    bool hasPending_ = false;

    std::string lastSent_;
    uint64_t lastSentTick_ = 0;
    uint64_t nonce_ = 0;
};
