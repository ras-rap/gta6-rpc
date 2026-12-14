#pragma once

#include <windows.h>

#include <string>

// GTA6RPC.ini, read once at plugin load from the folder ViceHook.dll sits in (the layer's mods folder).
struct Config {
    std::string clientId;     // Discord application id: the ini's, else the one this build ships with; empty = idle
    bool clientIdFromBuild = false;
    std::string largeImage;   // asset key uploaded to that application, or empty
    std::string smallImage;
    int refreshSeconds = 15;      // shortest gap between two SET_ACTIVITY frames (Discord allows 5 per 20 s)
    int playedBeforeMinutes = 0;  // time the player says they had played before the plugin was installed
    bool showClock = true;
    bool showPlaytime = true;
    bool showProgress = true;
    bool noticeAtStart = true;
};

// Folder ViceHook.dll was loaded from, without a trailing backslash; empty when it is not loaded.
std::wstring ModsFolder();

// Where GTA6RPC.ini and the playtime file live: beside the .asi when the loader keeps it and a GTA6RPC.ini is already
// there (VISE loads plugins\*.asi in place), else in the layer's plugins folder, else beside ViceHook.dll (an older
// ViceHook copies its .asi files to %TEMP%, so its own folder is the one that stays put).
std::wstring ConfigFolder(HMODULE self);

Config LoadConfig(const std::wstring& iniPath);

// A Discord application id: 17 to 20 digits. Anything else is a typo, not an id.
bool ValidAppId(const std::string& id);

// UTF-8 -> UTF-16 and back, for the few Win32 calls that need wide strings.
std::wstring Widen(const std::string& utf8);
std::string Narrow(const std::wstring& wide);
