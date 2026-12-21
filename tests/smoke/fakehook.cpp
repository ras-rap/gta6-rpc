// A stand-in ViceHook.dll for the smoke test: exports the same names, answers the natives the plugin reads, and
// hands the registered script to the host. Never shipped.
#define VICEHOOK_BUILDING 1
#include "main.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

void (*g_script)(void) = nullptr;
uint64_t g_ret[16];
uint64_t g_args[16];
int g_argc = 0;
uint64_t g_native = 0;
int g_threads = 0;
bool g_mission = false;
int64_t g_wallet = 1234;
int64_t g_checking = 5000;
int g_hour = 14;
int g_minute = 32;
bool g_noFlow = false;
char g_notice[512];

void FakeLog(const char* fmt, ...) {
    char line[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    FILE* f = nullptr;
    if (fopen_s(&f, "FakeViceHook.log", "a") == 0 && f) {
        fprintf(f, "%s\n", line);
        fclose(f);
    }
}

}  // namespace

VH_API void scriptRegister(HMODULE, void (*main)()) { g_script = main; }
VH_API void scriptUnregister(HMODULE) { g_script = nullptr; }
VH_API void scriptWait(DWORD ms) { Sleep(ms ? ms : 1); }
VH_API void nativeInit(uint64_t id) {
    g_native = id;
    g_argc = 0;
}
VH_API void nativePush64(uint64_t cell) {
    if (g_argc < 16) g_args[g_argc++] = cell;
}
VH_API uint64_t* nativeCall() {
    std::memset(g_ret, 0, sizeof g_ret);
    switch (g_native) {
        case 0x6471F11FF69D8A77ull:  // PLAYER_PED_ID
            g_ret[0] = 1;
            g_ret[1] = 2;
            break;
        case 0x6DEF2C9A2589560Cull:  // GET_ENTITY_MODEL
            g_ret[0] = 0x6B13B6B43F959856ull;
            break;
        case 0x8B7745B99260A055ull:  // IS_PED_MALE
            g_ret[0] = 1;
            break;
        case 0x6C660BB25792A0F9ull: {  // GET_ENTITY_COORDS: x and y in one cell, z in the next
            // The Vice Regal Hotel in Washington Beach, Vice Beach: a place the location table knows.
            const float x = 1409.4f, y = 2803.2f;
            uint32_t packed[2];
            std::memcpy(packed, &x, sizeof x);
            std::memcpy(packed + 1, &y, sizeof y);
            uint64_t cell = 0;
            std::memcpy(&cell, packed, sizeof cell);
            g_ret[0] = cell;
            g_ret[1] = 0;
            break;
        }
        case 0x232797B2C6C7D147ull:  // SCRIPT_THREAD_ITERATOR_RESET
            g_threads = 0;
            break;
        case 0x817C8283C31C04E9ull:  // SCRIPT_THREAD_ITERATOR_GET_NEXT_THREAD_ID
            g_ret[0] = g_threads < 3 ? static_cast<uint64_t>(++g_threads) : 0xFFFFFFFFull;
            break;
        case 0xCA4D7C2F8DB34762ull:  // _GET_HASH_OF_THREAD: the mission's own script while it runs
            g_ret[0] = g_mission && g_args[0] == 2 ? 0x03DA4607ull : 0x99999999ull;
            break;
        case 0x3D4E6E6637D30DF7ull:  // GET_CLOCK_HOURS
            g_ret[0] = static_cast<uint64_t>(g_hour);
            break;
        case 0x47DC2440B1E9DDCEull:  // GET_CLOCK_MINUTES
            g_ret[0] = static_cast<uint64_t>(g_minute);
            break;
        default:
            break;
    }
    return g_ret;
}
VH_API BOOL nativeExists(uint64_t id) { return id == 0x8B7745B99260A055ull ? TRUE : FALSE; }

VH_API void keyboardHandlerRegister(KeyboardHandler) {}
VH_API void keyboardHandlerUnregister(KeyboardHandler) {}
VH_API void blockGameInput(uint32_t) {}
VH_API void blockGameKey(int) {}
VH_API BOOL getPadState(VhPad* out) {
    if (out) std::memset(out, 0, sizeof *out);
    return FALSE;
}
VH_API void drawRect(float, float, float, float, uint32_t) {}
VH_API void drawText(const char*, float, float, float, uint32_t, int) {}
VH_API int createTexture(const char*) { return -1; }
VH_API void drawImage(int, float, float, float, float, float) {}
VH_API void showNotification(const char* utf8) {
    if (!utf8) return;
    strncpy_s(g_notice, utf8, _TRUNCATE);
    FakeLog("notification: %s", utf8);
}
VH_API BOOL spawnObject(uint64_t, Vector3, Object*) { return FALSE; }
VH_API BOOL spawnVehicle(uint64_t, Vector3, float, Vehicle*) { return FALSE; }
VH_API BOOL spawnPed(uint64_t, Vector3, float, Ped*) { return FALSE; }
VH_API BOOL giveWeapon(Ped, uint32_t) { return FALSE; }
VH_API int getVehicleParts(Vehicle, uint32_t*, int) { return -1; }
VH_API BOOL addVehiclePart(Vehicle, uint32_t) { return FALSE; }
VH_API BOOL removeVehiclePart(Vehicle, uint32_t) { return FALSE; }
VH_API BOOL addStoryCash() { return FALSE; }

VH_API int flowRun(const char* line, char* out, int cap) {
    if (g_noFlow) {
        snprintf(out, static_cast<size_t>(cap), "flow only knows build 1.0.2.1");
        return 0;
    }
    const char* head =
        "program 0x1234  runner type rec 0x10 (hash 0x20)  state rec 0x30  provider rec 0x40\n"
        "runner 0x50  state 0x60  active nodes 1  (runners: 0x50:1; the biggest is used)\n";
    std::string text = head;
    if (line && std::strstr(line, "guid")) {
        // A running mission's content node is listening for its result; an offer's is not.
        const bool running = g_mission && std::strstr(line, "8584206E") != nullptr;
        snprintf(out, static_cast<size_t>(cap),
                 "node 0x8584206E  content GUID 0102030405060708090A0B0C0D0E0F10  type 0x10 (codes 0..4)  "
                 "behaviour 0x20  result 0  listening %d  deferred 0x0",
                 running ? 1 : 0);
        return 1;
    }
    if (line && std::strstr(line, "active")) {
        text += "AA6777D0 9D6E8379 ";
        if (g_mission) text += "8584206E ";
    } else if (line && std::strstr(line, "finished")) {
        text += "5C26B547 8584206E ";
        text += "A03CE927 11111111 ";
    }
    snprintf(out, static_cast<size_t>(cap), "%s", text.c_str());
    return 1;
}

VH_API uint32_t getGameVersion() { return 1794606036u; }
VH_API uint32_t getHookVersion() { return 0x00000900u; }
VH_API void logLine(const char* utf8) { FakeLog("%s", utf8 ? utf8 : ""); }
VH_API void* getGameBase() { return nullptr; }
VH_API int getNativeCount() { return 6820; }
VH_API int getLayerName(char* out, int cap) {
    // What ViceHook 0.7.0 and newer print. VODKA maps the game as larp-image-*.dll too, so "vodka" only shows in
    // the exe part of the line.
    const bool vodka = GetEnvironmentVariableA("FAKE_LAYER_VODKA", nullptr, 0) > 0;
    const bool fork = GetEnvironmentVariableA("FAKE_LAYER_FORK", nullptr, 0) > 0;
    const char* name = vodka ? "larp (vodka.exe; game image larp-image-b99f876b74d4a77f.dll)"
                      : fork  ? "larp (minixs.exe; game image larp-image-1a2b3c4d5e6f.dll)"
                              : "larp (larp.exe; game image larp-image-test.dll)";
    snprintf(out, static_cast<size_t>(cap), "%s", name);
    return static_cast<int>(std::strlen(name));
}
VH_API int getLogPath(char* out, int cap) {
    snprintf(out, static_cast<size_t>(cap), "%s", "ViceHook.log");
    return 10;
}
VH_API int getPatterns(char* out, int cap) {
    snprintf(out, static_cast<size_t>(cap), "%s", "6 of 6 engine patterns resolved");
    return 31;
}
VH_API void pluginsReload() {}
VH_API int getPluginCount() { return 1; }
VH_API int getPluginInfo(int index, char* name, int cap, uint32_t* error) {
    if (index != 0) return -1;
    snprintf(name, static_cast<size_t>(cap), "%s", "GTA6RPC.asi");
    if (error) *error = 0;
    return 12;
}

// ---- the ViceHook exports the plugin looks up at run time ----
// ViceHook's VhFlow (main.h of 0.10.0 and later): running, ticking, busy, activeNodes.
struct VhFlowShim { BOOL running, ticking, busy; int activeNodes; };

VH_API BOOL getFlowState(VhFlowShim* out) {
    if (!out) return FALSE;
    out->running = TRUE;
    out->ticking = g_mission ? FALSE : TRUE;  // the game holds the runner while a mission runs
    out->busy = FALSE;
    out->activeNodes = g_mission ? 3 : 2;
    return TRUE;
}
VH_API int getFlowActiveNodes(uint32_t* out, int cap) {
    const uint32_t nodes[] = {0xAA6777D0u, 0x9D6E8379u, 0x8584206Eu};  // Lab Fees, Gear Up, Gone Fishing
    const int count = g_mission ? 3 : 2;
    if (out) for (int i = 0; i < count && i < cap; i++) out[i] = nodes[i];
    return count;
}
VH_API int64_t moneyGet(int which) {
    switch (which) {
        case 0: return g_wallet;
        case 1: return 9999;  // Jason's stash: the plugin leaves it out
        case 2: return g_checking;
        case 3: return 0;
        default: return -1;
    }
}
VH_API void FakeSetWallet(int64_t amount) { g_wallet = amount; }

// Test-only exports the host uses to drive the stand-in game.
VH_API void (*FakeGetScriptMain())(void) { return g_script; }
VH_API void FakeSetClock(int hour, int minute) {
    g_hour = hour;
    g_minute = minute;
}
VH_API int FakeLastNotification(char* out, int cap) {
    snprintf(out, static_cast<size_t>(cap), "%s", g_notice);
    return static_cast<int>(std::strlen(g_notice));
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        char buf[8] = {};
        g_noFlow = GetEnvironmentVariableA("FAKE_NO_FLOW", buf, sizeof buf) > 0;
        g_mission = GetEnvironmentVariableA("FAKE_MISSION", buf, sizeof buf) > 0;
    }
    return TRUE;
}
