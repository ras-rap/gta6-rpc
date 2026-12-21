#include "discord.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "main.h"
#include "pipe_name.h"

namespace {

constexpr uint32_t kMaxFrame = 1u << 20;

void Log(const std::string& text) { logLine(("GTA6RPC: " + text).c_str()); }

// Discord echoes the activity it stored, with the button URL it resolved, in "metadata.button_urls". Say so once: a
// player's own profile often hides the button, and this is what tells them Discord has it anyway.
void NoteAcceptedActivity(const std::string& json) {
    static std::string lastUrl;
    const std::string key = "\"button_urls\":[\"";
    size_t at = json.find(key);
    if (at == std::string::npos) return;
    size_t begin = at + key.size();
    size_t end = json.find('"', begin);
    if (end == std::string::npos) return;
    std::string url = json.substr(begin, end - begin);
    if (url == lastUrl) return;
    lastUrl = url;
    Log("Discord has the button: " + url);
}

// Discord closes the pipe with a code and a message when it will not take the handshake ("Invalid Client ID"); say
// what it said, once per distinct message so a wrong client id does not fill ViceHook.log.
void LogRefusal(const std::string& json) {
    static std::string last;
    if (json == last) return;
    last = json;
    Log("Discord closed the connection: " + json);
}

std::string Escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8);
    for (unsigned char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

void PutText(std::string& json, const char* key, const std::string& value, bool first) {
    if (value.empty()) return;
    if (!first) json += ',';
    json += '"';
    json += key;
    json += "\":\"";
    json += Escape(value);
    json += '"';
}

bool PopFrame(std::string& buffer, int& op, std::string& json) {
    if (buffer.size() < 8) return false;
    uint32_t header[2];
    std::memcpy(header, buffer.data(), sizeof header);
    op = static_cast<int>(header[0]);
    uint32_t len = header[1];
    if (len > kMaxFrame) {
        buffer.clear();
        return false;
    }
    if (buffer.size() < 8 + len) return false;
    json.assign(buffer.data() + 8, len);
    buffer.erase(0, 8 + len);
    return true;
}

}  // namespace

DiscordRpc::~DiscordRpc() { Stop(); }

void DiscordRpc::Start(const std::string& clientId, int refreshSeconds) {
    if (thread_) return;
    clientId_ = clientId;
    refreshMs_ = std::max(5000, refreshSeconds * 1000);
    stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    readEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    writeEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!stopEvent_ || !readEvent_ || !writeEvent_) return;
    thread_ = CreateThread(nullptr, 0, [](void* self) -> DWORD {
        static_cast<DiscordRpc*>(self)->Run();
        return 0;
    }, this, 0, nullptr);
}

void DiscordRpc::Stop() {
    if (!thread_) return;
    SetEvent(stopEvent_);
    WaitForSingleObject(thread_, 4000);
    CloseHandle(thread_);
    thread_ = nullptr;
    CloseHandle(stopEvent_);
    CloseHandle(readEvent_);
    CloseHandle(writeEvent_);
    stopEvent_ = readEvent_ = writeEvent_ = nullptr;
}

void DiscordRpc::Set(const Activity& activity) {
    std::lock_guard<std::mutex> lock(lock_);
    pending_ = activity;
    hasPending_ = true;
}

void DiscordRpc::Run() {
    bool reported = false;
    while (WaitForSingleObject(stopEvent_, 0) == WAIT_TIMEOUT) {
        if (!Connect()) {
            if (!reported) Log("no Discord IPC pipe found; is Discord running?");
            reported = true;
            WaitForSingleObject(stopEvent_, 5000);
            continue;
        }
        reported = false;
        if (Handshake()) {
            Log("connected to " + std::string("Discord IPC"));
            Loop();
        }
        Disconnect();
        WaitForSingleObject(stopEvent_, 2000);
    }
}

bool DiscordRpc::Connect() {
    for (int i = 0; i < 10; i++) {
        wchar_t path[64];
        swprintf(path, ARRAYSIZE(path), GTA6RPC_PIPE_PATH, i);
        pipe_ = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED,
                            nullptr);
        if (pipe_ != INVALID_HANDLE_VALUE) return true;
        if (GetLastError() == ERROR_PIPE_BUSY) {
            if (WaitNamedPipeW(path, 200)) {
                pipe_ = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OVERLAPPED, nullptr);
                if (pipe_ != INVALID_HANDLE_VALUE) return true;
            }
        }
    }
    pipe_ = INVALID_HANDLE_VALUE;
    return false;
}

void DiscordRpc::Disconnect() {
    if (pipe_ == INVALID_HANDLE_VALUE) return;
    SendFrame(2, "{}");
    if (readPending_) {
        CancelIoEx(pipe_, &readOverlapped_);
        WaitForSingleObject(readEvent_, 1000);
        readPending_ = false;
    }
    CloseHandle(pipe_);
    pipe_ = INVALID_HANDLE_VALUE;
    incoming_.clear();
    lastSent_.clear();
    lastSentTick_ = 0;
}

bool DiscordRpc::Handshake() {
    std::string hello = "{\"v\":1,\"client_id\":\"" + Escape(clientId_) + "\"}";
    if (!SendFrame(0, hello)) return false;
    // Wait for the READY dispatch (or an error) before showing anything: an application id Discord does not know
    // is worth one log line, not a reconnect storm.
    const uint64_t deadline = GetTickCount64() + 5000;
    while (GetTickCount64() < deadline) {
        if (WaitForSingleObject(stopEvent_, 0) != WAIT_TIMEOUT) return false;
        std::string error;
        if (!ReadSome(50, &error)) {
            if (!error.empty()) Log(error);
            return false;
        }
        int op = 0;
        std::string json;
        while (PopFrame(incoming_, op, json)) {
            if (op == 2) {
                LogRefusal(json);
                return false;
            }
            if (op == 3) {
                SendFrame(4, json);
                continue;
            }
            if (op != 1) continue;
            if (json.find("\"evt\":\"ERROR\"") != std::string::npos) {
                Log("Discord refused the connection, check clientId in GTA6RPC.ini: " + json);
                return false;
            }
            if (json.find("\"evt\":\"READY\"") != std::string::npos) return true;
        }
    }
    Log("Discord did not answer the handshake");
    return false;
}

void DiscordRpc::Loop() {
    for (;;) {
        if (WaitForSingleObject(stopEvent_, 0) != WAIT_TIMEOUT) return;
        std::string error;
        if (!ReadSome(50, &error)) {
            if (!error.empty()) Log(error);
            return;
        }
        int op = 0;
        std::string json;
        while (PopFrame(incoming_, op, json)) {
            if (op == 2) return;
            if (op == 3) {
                SendFrame(4, json);
                continue;
            }
            if (op != 1) continue;
            if (json.find("\"evt\":\"ERROR\"") != std::string::npos)
                Log("Discord error frame: " + json);
            else if (json.find("SET_ACTIVITY") != std::string::npos)
                NoteAcceptedActivity(json);
        }
        SendActivity();
    }
}

void DiscordRpc::SendActivity() {
    Activity activity;
    {
        std::lock_guard<std::mutex> lock(lock_);
        if (!hasPending_) return;
        activity = pending_;
    }
    const std::string body = ActivityJson(activity);
    const uint64_t now = GetTickCount64();
    if (body == lastSent_) {
        if (now - lastSentTick_ < 60000) return;  // unchanged: refresh once a minute so it does not go stale
    } else if (now - lastSentTick_ < static_cast<uint64_t>(refreshMs_)) {
        return;  // Discord takes 5 activity updates per 20 s
    }
    char nonce[32];
    snprintf(nonce, sizeof nonce, "%llu", static_cast<unsigned long long>(++nonce_));
    std::string frame = "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(GetCurrentProcessId()) +
                        ",\"activity\":" + body + "},\"nonce\":\"" + nonce + "\"}";
    if (!SendFrame(1, frame)) return;
    lastSent_ = body;
    lastSentTick_ = now;
}

std::string DiscordRpc::ActivityJson(const Activity& activity) const {
    std::string json = "{";
    PutText(json, "details", activity.details, true);
    if (activity.state.size() >= 2) PutText(json, "state", activity.state, json.size() == 1);  // Discord's floor
    if (activity.startMs > 0) {
        if (json.size() > 1) json += ',';
        json += "\"timestamps\":{\"start\":" + std::to_string(activity.startMs) + "}";
    }
    bool assets = !activity.largeImage.empty() || !activity.smallImage.empty();
    if (assets) {
        if (json.size() > 1) json += ',';
        std::string block = "{";
        PutText(block, "large_image", activity.largeImage, true);
        PutText(block, "small_image", activity.smallImage, block.size() == 1);
        block += '}';
        json += "\"assets\":" + block;
    }
    if (!activity.buttonLabel.empty() && !activity.buttonUrl.empty()) {
        if (json.size() > 1) json += ',';
        std::string button = "{";
        PutText(button, "label", activity.buttonLabel, true);
        PutText(button, "url", activity.buttonUrl, button.size() == 1);
        button += '}';
        json += "\"buttons\":[" + button + "]";
    }
    json += '}';
    return json;
}

bool DiscordRpc::SendFrame(int op, const std::string& json) {
    if (pipe_ == INVALID_HANDLE_VALUE) return false;
    std::string frame(8 + json.size(), '\0');
    uint32_t header[2] = {static_cast<uint32_t>(op), static_cast<uint32_t>(json.size())};
    std::memcpy(frame.data(), header, sizeof header);
    std::memcpy(frame.data() + 8, json.data(), json.size());

    OVERLAPPED ov = {};
    ov.hEvent = writeEvent_;
    DWORD wrote = 0;
    if (!WriteFile(pipe_, frame.data(), static_cast<DWORD>(frame.size()), &wrote, &ov)) {
        if (GetLastError() != ERROR_IO_PENDING) return false;
        if (WaitForSingleObject(writeEvent_, 2000) != WAIT_OBJECT_0) {
            CancelIoEx(pipe_, &ov);
            WaitForSingleObject(writeEvent_, 1000);
            return false;
        }
        if (!GetOverlappedResult(pipe_, &ov, &wrote, FALSE)) return false;
        wrote = ov.InternalHigh ? static_cast<DWORD>(ov.InternalHigh) : wrote;
    }
    return wrote == frame.size();
}

bool DiscordRpc::ReadSome(DWORD timeoutMs, std::string* error) {
    if (pipe_ == INVALID_HANDLE_VALUE) return false;
    // The read is left pending across a timeout instead of cancelled: cancelling it throws away whatever Discord
    // sent in the meantime, and a lost READY frame costs a whole reconnect.
    if (!readPending_) {
        std::memset(&readOverlapped_, 0, sizeof readOverlapped_);
        readOverlapped_.hEvent = readEvent_;
        DWORD got = 0;
        if (ReadFile(pipe_, readBuffer_, sizeof readBuffer_, &got, &readOverlapped_)) {
            if (got == 0) {
                *error = "Discord closed the pipe";
                return false;
            }
            incoming_.append(readBuffer_, got);
            return true;
        }
        DWORD err = GetLastError();
        if (err != ERROR_IO_PENDING) {
            *error = "reading from Discord failed (error " + std::to_string(err) + ")";
            return false;
        }
        readPending_ = true;
    }
    if (WaitForSingleObject(readEvent_, timeoutMs) != WAIT_OBJECT_0) return true;  // still pending, nothing lost
    DWORD got = 0;
    BOOL done = GetOverlappedResult(pipe_, &readOverlapped_, &got, FALSE);
    readPending_ = false;
    if (!done) {
        *error = "reading from Discord failed (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    if (got == 0) {
        *error = "Discord closed the pipe";
        return false;
    }
    incoming_.append(readBuffer_, got);
    return true;
}
