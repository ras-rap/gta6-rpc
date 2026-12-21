// Smoke test for GTA6RPC.asi without the game: a stand-in ViceHook.dll plays the game (fakehook.cpp) and this host
// plays the local Discord client over \\.\pipe\discord-ipc-0, then checks what the plugin actually sent.
//
//   smoketest.exe normal      the game with the story flow readable
//   smoketest.exe noflow      the flow cannot be read (another game build, or an older ViceHook)
//   smoketest.exe noini       no GTA6RPC.ini and no client id yet
//   smoketest.exe reconnect   Discord hangs up after the first presence and the plugin has to come back
//   smoketest.exe vodka       VODKA: larp-image-*.dll as the game image, vodka.exe as the layer exe
//   smoketest.exe fork        a Lab build (MiniXS) named in ViceHook's layer line
//   smoketest.exe shipped     a build with a Discord application id baked in, and no id in GTA6RPC.ini
//   smoketest.exe mission     a mission's own script is running, so the card names it instead of the place
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <functional>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;

void Check(bool ok, const char* what, const std::string& detail = {}) {
    printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", what, detail.empty() ? "" : ": ", detail.c_str());
    if (!ok) g_failures++;
}

bool ReadExact(HANDLE pipe, void* data, DWORD size) {
    char* out = static_cast<char*>(data);
    DWORD done = 0;
    while (done < size) {
        DWORD got = 0;
        if (!ReadFile(pipe, out + done, size - done, &got, nullptr) || got == 0) return false;
        done += got;
    }
    return true;
}

struct DiscordStandIn {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    HANDLE listening = nullptr;
    std::mutex lock;
    std::string handshake;
    std::string pong;
    std::vector<std::string> activities;
    std::string error;

    bool SendFrame(int op, const std::string& json) {
        std::string frame(8 + json.size(), '\0');
        uint32_t header[2] = {static_cast<uint32_t>(op), static_cast<uint32_t>(json.size())};
        std::memcpy(frame.data(), header, sizeof header);
        std::memcpy(frame.data() + 8, json.data(), json.size());
        DWORD wrote = 0;
        return WriteFile(pipe, frame.data(), static_cast<DWORD>(frame.size()), &wrote, nullptr) != 0;
    }

    bool ReadFrame(int& op, std::string& json) {
        uint32_t header[2] = {};
        if (!ReadExact(pipe, header, sizeof header)) return false;
        op = static_cast<int>(header[0]);
        json.assign(header[1], '\0');
        return header[1] == 0 || ReadExact(pipe, json.data(), header[1]);
    }

    // Set by the reconnect test: hang up after the first activity and take a second connection.
    bool dropAfterFirstActivity = false;
    std::vector<std::string> handshakes;

    void Run() {
        const int sessions = dropAfterFirstActivity ? 2 : 1;
        for (int i = 0; i < sessions; i++)
            if (!OneSession()) return;
    }

    bool OneSession() {
        pipe = CreateNamedPipeW(L"\\\\.\\pipe\\gta6rpc-test-0", PIPE_ACCESS_DUPLEX,
                                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 1 << 16, 1 << 16, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            error = "could not create the pipe (another test still running?)";
            SetEvent(listening);
            return false;
        }
        SetEvent(listening);
        if (!ConnectNamedPipe(pipe, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) {
            error = "ConnectNamedPipe failed";
            return false;
        }
        int op = 0;
        std::string json;
        if (!ReadFrame(op, json)) {
            error = "no handshake frame";
            return false;
        }
        {
            std::lock_guard<std::mutex> guard(lock);
            handshake = op == 0 ? json : "<wrong opcode " + std::to_string(op) + ">";
            handshakes.push_back(handshake);
        }
        if (!SendFrame(1, "{\"cmd\":\"DISPATCH\",\"evt\":\"READY\",\"data\":{\"v\":1}}")) return false;
        if (!SendFrame(3, "pingtest")) return false;  // the plugin has to answer with PONG
        for (;;) {
            if (!ReadFrame(op, json)) {
                CloseHandle(pipe);
                pipe = INVALID_HANDLE_VALUE;
                return true;  // the plugin hung up: take the next connection
            }
            bool drop = false, echo = false;
            {
                std::lock_guard<std::mutex> guard(lock);
                if (op == 4) {
                    pong = json;
                } else if (op == 1 && json.find("SET_ACTIVITY") != std::string::npos) {
                    activities.push_back(json);
                    drop = dropAfterFirstActivity && activities.size() == 1;
                    echo = true;
                }
            }
            if (echo) {  // what Discord sends back after taking an activity: the button URL it resolved
                SendFrame(1, "{\"cmd\":\"SET_ACTIVITY\",\"data\":{\"buttons\":[\"x\"],\"metadata\":{\"button_urls\":"
                             "[\"https://example.test/layer\"]}},\"evt\":null,\"nonce\":\"echo\"}");
                echo = false;
            }
            if (drop) {
                CloseHandle(pipe);
                pipe = INVALID_HANDLE_VALUE;
                return true;
            }
        }
    }
};

bool WaitFor(const std::function<bool()>& done, int seconds) {
    for (int i = 0; i < seconds * 20; i++) {
        if (done()) return true;
        Sleep(50);
    }
    return done();
}

}  // namespace

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string mode = argc > 1 ? argv[1] : "";
    const bool noFlow = mode == "noflow";
    const bool noIni = mode == "noini";
    const bool reconnect = mode == "reconnect";
    const bool vodka = mode == "vodka";
    const bool fork = mode == "fork";
    const bool shipped = mode == "shipped";
    const bool mission = mode == "mission";
    if (argc != 2 || (mode != "normal" && !noFlow && !noIni && !reconnect && !vodka && !fork && !shipped && !mission)) {
        printf("usage: smoketest.exe normal|noflow|noini|reconnect|vodka|fork|shipped|mission\n");
        return 2;
    }

    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, ARRAYSIZE(exePath));
    std::wstring folder = exePath;
    folder.resize(folder.find_last_of(L"\\/"));
    SetCurrentDirectoryW(folder.c_str());
    SetDllDirectoryW(folder.c_str());
    if (noFlow) SetEnvironmentVariableW(L"FAKE_NO_FLOW", L"1");
    if (vodka) SetEnvironmentVariableW(L"FAKE_LAYER_VODKA", L"1");
    if (fork) SetEnvironmentVariableW(L"FAKE_LAYER_FORK", L"1");
    // Stand-in layer exes: larp.exe carries a version of its own, vodka.exe does not and only the launcher beside it
    // does, which is how VODKA ships.
    if (vodka) Check(LoadLibraryW(L"vodka.exe") != nullptr, "the stand-in VODKA exe loads");
    else if (fork) Check(LoadLibraryW(L"minixs.exe") != nullptr, "the stand-in build's exe loads");
    else Check(LoadLibraryW(L"larp.exe") != nullptr, "the stand-in layer exe loads");

    const std::wstring iniPath = folder + L"\\GTA6RPC.ini";
    DeleteFileW(iniPath.c_str());
    if (!noIni) {
        FILE* ini = nullptr;
        _wfopen_s(&ini, iniPath.c_str(), L"w");
        if (!ini) {
            printf("cannot write %ls\n", iniPath.c_str());
            return 2;
        }
        fprintf(ini,
                "[discord]\nclientId=%s\nlargeImage=gta6\nsmallImage=\nrefreshSeconds=5\n"
                "showClock=1\nshowProgress=1\nnoticeAtStart=1\n",
                shipped ? "" : "123456789012345678");
        fclose(ini);
    }

    DiscordStandIn discord;
    discord.dropAfterFirstActivity = reconnect;
    discord.listening = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread server([&] { discord.Run(); });
    WaitForSingleObject(discord.listening, 5000);

    if (noIni) {
        // No GTA6RPC.ini at all: the plugin has to write the documented template and stay idle without a client id.
        HMODULE hookEarly = LoadLibraryW(L"ViceHook.dll");
        auto noticeOf = reinterpret_cast<int (*)(char*, int)>(GetProcAddress(hookEarly, "FakeLastNotification"));
        HMODULE idle = LoadLibraryW((folder + L"\\GTA6RPC.asi").c_str());
        Check(idle != nullptr, "the plugin DLL loads without an ini");
        auto idleScript = reinterpret_cast<void (*(*)())(void)>(GetProcAddress(hookEarly, "FakeGetScriptMain"));
        std::thread idleThread([&] {
            if (auto main = idleScript()) main();
        });
        Sleep(2500);
        char created[2048] = {};
        FILE* read = nullptr;
        _wfopen_s(&read, iniPath.c_str(), L"rb");
        size_t got = read ? fread(created, 1, sizeof created - 1, read) : 0;
        if (read) fclose(read);
        std::string text(created, got);
        Check(text.find("[discord]") != std::string::npos && text.find("clientId=") != std::string::npos,
              "the ini template is written when there is none");
        char idleNotice[512] = {};
        if (noticeOf) noticeOf(idleNotice, sizeof idleNotice);
        Check(std::strstr(idleNotice, "clientId") != nullptr, "the notice says the client id is missing", idleNotice);
        Check(discord.handshake.empty(), "nothing is sent without a client id");
        fflush(stdout);
        server.detach();
        idleThread.detach();
        printf("%s\n", g_failures ? "SMOKE TEST FAILED" : "SMOKE TEST PASSED");
        return g_failures ? 1 : 0;
    }

    std::wstring asiPath = folder + (shipped ? L"\\GTA6RPC-shipped.asi" : L"\\GTA6RPC.asi");
    HMODULE plugin = LoadLibraryW(asiPath.c_str());
    Check(plugin != nullptr, "the plugin DLL loads", plugin ? "" : "LoadLibraryW failed");
    if (!plugin) {
        printf("GTA6RPC.asi must sit beside smoketest.exe (build.bat copies it)\n");
        return 1;
    }
    HMODULE hook = GetModuleHandleW(L"ViceHook.dll");
    auto getScript = reinterpret_cast<void (*(*)())(void)>(GetProcAddress(hook, "FakeGetScriptMain"));
    auto setWallet = reinterpret_cast<void (*)(int64_t)>(GetProcAddress(hook, "FakeSetWallet"));
    auto startMission = reinterpret_cast<void (*)()>(GetProcAddress(hook, "FakeStartMission"));
    auto lastNotice = reinterpret_cast<int (*)(char*, int)>(GetProcAddress(hook, "FakeLastNotification"));
    Check(getScript && setWallet && startMission && lastNotice, "the stand-in hook exports its test hooks");
    if (!getScript || !setWallet || !startMission || !lastNotice) return 1;

    std::thread script([&] {
        if (auto main = getScript()) main();
    });

    Check(WaitFor([&] {
              std::lock_guard<std::mutex> guard(discord.lock);
              return !discord.activities.empty();
          }, 20),
          "a SET_ACTIVITY frame arrives");

    std::string first;
    {
        std::lock_guard<std::mutex> guard(discord.lock);
        first = discord.activities.empty() ? std::string() : discord.activities.front();
    }
    printf("frame: %s\n", first.c_str());

    Check(discord.handshake == (shipped ? "{\"v\":1,\"client_id\":\"987654321098765432\"}"
                                        : "{\"v\":1,\"client_id\":\"123456789012345678\"}"),
          shipped ? "the handshake carries the id baked into the build" : "handshake carries the configured client id",
          discord.handshake);
    Check(WaitFor([&] {
              std::lock_guard<std::mutex> guard(discord.lock);
              return discord.pong == "pingtest";
          }, 5),
          "a PING is answered with PONG", discord.pong);
    Check(first.find("\"pid\":" + std::to_string(GetCurrentProcessId())) != std::string::npos,
          "the activity names this process");
    Check(first.find("\"timestamps\":{\"start\":") != std::string::npos, "the activity carries a session start");

    char notice[512] = {};
    lastNotice(notice, sizeof notice);
    Check(std::strstr(notice, "GTA6RPC") != nullptr, "the start notice is shown in game", notice);

    if (mission) {
        Check(first.find("\"state\":\"Vice Regal Hotel \xC2\xB7 Chapter 2 \xC2\xB7 $6,234 \xC2\xB7 3/148 "
                         "missions\"") != std::string::npos,
              "free roaming first: the place, not an offer", first);
        startMission();  // Girls' Trip starts: the runner is held and its node leaves the active set
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> guard(discord.lock);
                  return discord.activities.size() >= 2;
              }, 20),
              "the card changes when the mission starts");
        std::string now;
        {
            std::lock_guard<std::mutex> guard(discord.lock);
            now = discord.activities.back();
        }
        printf("frame: %s\n", now.c_str());
        Check(now.find("\"state\":\"Girls' Trip \xC2\xB7 Chapter 2 \xC2\xB7 $6,234 \xC2\xB7 3/148 missions\"") !=
                  std::string::npos,
              "the mission that started is named, in place of where you are", now);
        FILE* log = nullptr;
        char text[16384] = {};
        _wfopen_s(&log, L"FakeViceHook.log", L"r");
        size_t got = log ? fread(text, 1, sizeof text - 1, log) : 0;
        if (log) fclose(log);
        Check(std::string(text, got).find("mission Girls' Trip (node 0x33EE17F7, Story, left the offers)") !=
                  std::string::npos,
              "the log says which node was taken as the mission");
    } else if (shipped) {
        Check(first.find("\"buttons\"") != std::string::npos, "a shipped build still fills the card", first);
    } else if (fork) {
        Check(first.find("\"buttons\":[{\"label\":\"MiniXS 1.2.0\",\"url\":\"https://github.com/Androtim/MiniXS\"}]") !=
                  std::string::npos,
              "a Lab build named in the layer line is linked instead of the layer under it", first);
    } else if (vodka) {
        Check(first.find("\"details\":\"Jason \xC2\xB7 VODKA 0.7.0\"") != std::string::npos,
              "the layer is on the card itself, not only in the button", first);
        Check(first.find("\"buttons\":[{\"label\":\"VODKA 0.7.0\",\"url\":\"https://github.com/skuza-oss/vodka\"}]") !=
                  std::string::npos,
              "VODKA wins over the larp image name, and its launcher's version is used", first);
        Check(first.find("\"large_text\"") == std::string::npos, "no layer text is left to need an asset per layer", first);
    } else if (reconnect) {
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> guard(discord.lock);
                  return discord.activities.size() >= 2;
              }, 30),
              "the presence comes back after Discord hangs up");
        size_t handshakeCount = 0;
        {
            std::lock_guard<std::mutex> guard(discord.lock);
            handshakeCount = discord.handshakes.size();
        }
        Check(handshakeCount == 2, "the plugin handshakes again after the pipe closed",
              std::to_string(handshakeCount));
    } else if (noFlow) {
        Check(first.find("\"details\":\"Jason \xC2\xB7 larp 0.5.5\"") != std::string::npos,
              "the card still names the lead and the layer without the flow", first);
        Check(first.find("\"state\":\"Vice Regal Hotel \xC2\xB7 $6,234\"") != std::string::npos,
              "the place and the cash are there, without chapter or mission count", first);
    } else {
        Check(first.find("\"buttons\":[{\"label\":\"larp 0.5.5\",\"url\":\"https://github.com/larpcity/larp\"}]") !=
                  std::string::npos,
              "the layer button carries the project's page", first);
        Check(WaitFor([&] {
              FILE* log = nullptr;
              char text[8192] = {};
              _wfopen_s(&log, L"FakeViceHook.log", L"r");
              size_t got = log ? fread(text, 1, sizeof text - 1, log) : 0;
              if (log) fclose(log);
              return std::string(text, got).find("Discord has the button: https://example.test/layer") != std::string::npos;
          }, 5),
          "the log says Discord took the button");
    Check(first.find("\"details\":\"Jason \xC2\xB7 larp 0.5.5\"") != std::string::npos,
              "the lead and the layer are in the details", first);
        Check(first.find("\"state\":\"Vice Regal Hotel \xC2\xB7 Chapter 2 \xC2\xB7 $6,234 \xC2\xB7 3/148 "
                         "missions\"") != std::string::npos,
              "the landmark, the chapter, the cash and the finished missions are in the state", first);

        setWallet(2234);
        Sleep(1500);
        size_t during = 0;
        {
            std::lock_guard<std::mutex> guard(discord.lock);
            during = discord.activities.size();
        }
        Check(during == 1, "a change inside the refresh window is not sent at once",
              std::to_string(during) + " frames");
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> guard(discord.lock);
                  return discord.activities.size() > 1;
              }, 15),
              "the change is sent once the window has passed");
        std::string last;
        {
            std::lock_guard<std::mutex> guard(discord.lock);
            last = discord.activities.back();
        }
        printf("frame: %s\n", last.c_str());
        Check(last.find("\"state\":\"Vice Regal Hotel \xC2\xB7 Chapter 2 \xC2\xB7 $7,234 \xC2\xB7 3/148 "
                        "missions\"") != std::string::npos,
              "the new cash reaches Discord", last);
    }

    printf("%s\n", g_failures ? "SMOKE TEST FAILED" : "SMOKE TEST PASSED");
    fflush(stdout);
    server.detach();
    script.detach();
    return g_failures ? 1 : 0;
}
