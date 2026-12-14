// GTA6RPC: a Discord Rich Presence plugin for GTA VI story mode under VIctory, larp, VODKA or darner.
//
// Shows who you are playing, the mission you are on, the in-game clock and how much of the story the save has
// finished, with the layer, its version and the game build in the small text line.
#include <windows.h>

#include <cstdio>
#include <string>

#include "config.h"
#include "discord.h"
#include "gamestate.h"
#include "layer.h"
#include "natives.h"
#include "places.h"
#include "playtime.h"
#include "progress.h"
#include "version.h"
#include "vhapi.h"

namespace {

// The two story leads' model keys (ViceHook docs/research/player-model.md). Which of them is Jason is decided by
// the ped's sex, not by the key.
constexpr uint64_t kLeadOne = 0x6B13B6B43F959856ull;  // player_story000_00
constexpr uint64_t kLeadTwo = 0xFBF1DAE41545B75Dull;  // player_story000_01
constexpr uint64_t kIsPedMale = 0x8B7745B99260A055ull;
constexpr DWORD kTickMs = 250;
constexpr DWORD kFinishedPollMs = 60000;  // each poll scans the game's script heaps, so not every frame
constexpr DWORD kMissionPollMs = 6000;    // which mission is running: a flow read and a thread sweep
constexpr size_t kMaxText = 128;         // Discord's limit for details and state
constexpr size_t kMaxButtonLabel = 32;   // Discord's limit for a button's label

Config g_config;
LayerInfo g_layer;
StoryTracker g_story;
PlayClock g_play;
DiscordRpc g_rpc;
int64_t g_sessionStartMs = 0;
uint64_t g_startTick = 0;
HMODULE g_self = nullptr;
DWORD g_lastFinishedPoll = 0;
DWORD g_lastMissionPoll = 0;
bool g_started = false;
bool g_noticeShown = false;
std::string g_notice;

// Cut to Discord's limit without splitting a UTF-8 sequence.
std::string Clip(std::string text) {
    if (text.size() <= kMaxText) return text;
    size_t cut = kMaxText;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) cut--;
    text.resize(cut);
    return text;
}

int64_t SessionStartMs() {
    FILETIME created = {}, exited = {}, kernel = {}, user = {};
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return 0;
    ULARGE_INTEGER ticks;
    ticks.LowPart = created.dwLowDateTime;
    ticks.HighPart = created.dwHighDateTime;
    constexpr int64_t kEpochOffsetMs = 11644473600000ll;  // 1601 -> 1970
    return static_cast<int64_t>(ticks.QuadPart / 10000) - kEpochOffsetMs;
}

std::string CharacterName(const GameState& state) {
    if (state.model != kLeadOne && state.model != kLeadTwo) return "Custom character";
    if (!nativeExists(kIsPedMale)) return "Story lead";
    return state.male ? "Jason" : "Lucia";
}

// "VODKA 0.7.0": the layer as its project is called, with the version its exe carries when it carries one.
std::string LayerLabel() {
    std::string text;
    if (!g_layer.label.empty())
        text = g_layer.label;
    else
        text = g_layer.name.empty() ? "unknown layer" : g_layer.name;
    if (!g_layer.version.empty()) text += " " + g_layer.version;
    return text;
}

// What the corner notice and ViceHook.log say: the label and the game build.
std::string LayerText() {
    std::string text = LayerLabel();
    if (!g_layer.gameBuild.empty()) text += " \xC2\xB7 " + g_layer.gameBuild;
    return text;
}

void AppendPart(std::string& line, const std::string& part) {
    if (part.empty()) return;
    if (!line.empty()) line += " \xC2\xB7 ";
    line += part;
}

Activity BuildActivity(const GameState& state, int64_t nowMs) {
    const StoryProgress& story = g_story.Get();
    Activity activity;
    // Who, and what the game is running under: the layer's name is on the card itself, since a client that does not
    // show the button would otherwise hide it.
    activity.details = CharacterName(state) + " \xC2\xB7 " + LayerLabel();
    // Where: the mission being played, else the landmark you are standing at, else the neighbourhood.
    const Place place = NearestPlace(state.x, state.y);
    if (!story.mission.empty())
        AppendPart(activity.state, story.mission);
    else if (!place.landmark.empty())
        AppendPart(activity.state, place.landmark);
    else
        AppendPart(activity.state, place.label);
    if (g_config.showClock) {
        char clock[8];
        snprintf(clock, sizeof clock, "%02d:%02d", state.hour, state.minute);
        AppendPart(activity.state, clock);
    }
    if (g_config.showPlaytime)
        AppendPart(activity.state,
                   FormatPlaytime(g_play.Seconds(nowMs) + g_config.playedBeforeMinutes * 60ll) + " played");
    if (g_config.showProgress && story.available && story.total > 0)
        AppendPart(activity.state, std::to_string(story.done) + "/" + std::to_string(story.total) + " missions");
    activity.largeImage = g_config.largeImage;
    activity.smallImage = g_config.smallImage;
    if (!g_layer.url.empty()) {  // the layer's project page: one image, one button, no per-layer asset to upload
        activity.buttonLabel = LayerLabel().substr(0, kMaxButtonLabel);
        activity.buttonUrl = g_layer.url;
    }
    activity.startMs = g_sessionStartMs;
    activity.details = Clip(activity.details);
    activity.state = Clip(activity.state);
    return activity;
}

// Written once, beside ViceHook.dll, when there is no GTA6RPC.ini yet: every key documented where it is set.
void EnsureIni(const std::wstring& path) {
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    static const char kTemplate[] =
        "; GTA6RPC.ini: Discord Rich Presence for GTA VI story mode, driven by a ViceHook plugin.\r\n"
        "; Keep it beside ViceHook.dll, in your layer's mods folder.\r\n"
        "[discord]\r\n"
        "; The application id of a Discord app (discord.com/developers/applications). Leave it empty to use the one\r\n"
        "; this build ships with; with neither, the presence stays off. The app's name is what Discord shows as the\r\n"
        "; game title.\r\n"
        "clientId=\r\n"
        "; Asset keys uploaded to that app; leave empty for no image.\r\n"
        "largeImage=gta6\r\n"
        "smallImage=\r\n"
        "; The shortest gap between two presence updates, in seconds (Discord takes 5 per 20 s, so 5 is the floor).\r\n"
        "refreshSeconds=15\r\n"
        "; What the presence shows beside where you are: the in-game clock, the time played with the plugin loaded, the\r\n"
        "; missions finished.\r\n"
        "showClock=1\r\n"
        "showPlaytime=1\r\n"
        "; Time played before this plugin was installed, in H:MM or whole hours: the game keeps no playtime a script can\r\n"
        "; read, so the plugin counts from its first run, and this adds what came before.\r\n"
        "playedBefore=0\r\n"
        "showProgress=1\r\n"
        "; A notice in game with the layer, its version and the game build, once per start.\r\n"
        "noticeAtStart=1\r\n";
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD wrote = 0;
    WriteFile(file, kTemplate, static_cast<DWORD>(sizeof kTemplate - 1), &wrote, nullptr);
    CloseHandle(file);
}

void EnsureStarted() {
    if (g_started) return;
    g_started = true;
    vhapi::Load();
    const std::wstring folder = ConfigFolder(g_self);
    EnsureIni(folder + L"\\GTA6RPC.ini");
    g_config = LoadConfig(folder + L"\\GTA6RPC.ini");
    logLine(("GTA6RPC " GTA6RPC_VERSION ": settings and playtime in " + Narrow(folder)).c_str());
    g_layer = DetectLayer();
    g_sessionStartMs = SessionStartMs();
    g_startTick = GetTickCount64();
    g_play.Begin(folder + L"\\GTA6RPC-playtime.txt", g_sessionStartMs);

    if (!vhapi::getLayerName)
        logLine(GetModuleHandleW(L"vise_core.dll")
                    ? "GTA6RPC: hosted by VISE, whose ViceHook layer has no getLayerName: the layer is read from the "
                      "exe it runs in"
                    : "GTA6RPC: this ViceHook has no getLayerName: the layer is read from the exe it runs in");
    logLine(("GTA6RPC " GTA6RPC_VERSION ": layer " + (g_layer.detail.empty() ? std::string("unknown") : g_layer.detail) +
             "; version " + (g_layer.version.empty() ? std::string("unknown") : g_layer.version) + "; game build " +
             (g_layer.gameBuild.empty() ? std::string("unknown") : g_layer.gameBuild))
                .c_str());
    if (g_config.clientId.empty()) {
        logLine("GTA6RPC: no Discord application id in GTA6RPC.ini and none in this build: presence is off");
        g_notice = "GTA6RPC: set clientId in GTA6RPC.ini (" + LayerText() + ")";
    } else {
        logLine((std::string("GTA6RPC: Discord application ") + g_config.clientId +
                 (g_config.clientIdFromBuild ? " (shipped with this build)" : " (from GTA6RPC.ini)"))
                    .c_str());
        g_rpc.Start(g_config.clientId, g_config.refreshSeconds);
        g_notice = "GTA6RPC: " + LayerText();
    }
    if (g_notice.rfind("GTA6RPC: ", 0) == 0)
        logLine(g_notice.c_str());
    else
        logLine(("GTA6RPC: " + g_notice).c_str());
}

void PollStory() {
    if (!g_story.CanQuery()) return;
    const DWORD now = GetTickCount();
    if (now - g_lastMissionPoll >= kMissionPollMs) {
        g_lastMissionPoll = now;
        g_story.PollMission();
    }
    const DWORD backoff = kFinishedPollMs << (g_story.Failures() < 3 ? g_story.Failures() : 3);
    if (now - g_lastFinishedPoll >= backoff) {
        g_lastFinishedPoll = now;
        g_story.PollFinished();
    }
}

void scriptMain() {
    EnsureStarted();
    for (;;) {
        const int64_t nowMs = g_sessionStartMs + static_cast<int64_t>(GetTickCount64() - g_startTick);
        GameState state = ReadGameState();
        PollStory();
        g_play.Checkpoint(nowMs);
        if (state.ok) {
            if (!g_noticeShown) {
                g_noticeShown = true;
                if (g_config.noticeAtStart && !g_notice.empty()) showNotification(g_notice.c_str());
            }
            g_rpc.Set(BuildActivity(state, nowMs));
        }
        WAIT(kTickMs);
    }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        scriptRegister(module, scriptMain);
    }
    if (reason == DLL_PROCESS_DETACH) {
        g_play.Save(g_sessionStartMs + static_cast<int64_t>(GetTickCount64() - g_startTick));
        g_rpc.Stop();
        scriptUnregister(module);
    }
    return TRUE;
}
