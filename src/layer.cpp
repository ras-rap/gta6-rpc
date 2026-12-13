#include "layer.h"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "config.h"
#include "vhapi.h"

namespace {

constexpr uint32_t kSeriesBuild = 1794606036u;  // game_scarlett_master.exe, version 1.0.2.1

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}

// <major>.<minor>[.<build>[.<revision>]], the trailing zero fields dropped: 0.5.5.0 -> "0.5.5".
std::string FormatVersion(DWORD ms, DWORD ls) {
    const DWORD fields[4] = {HIWORD(ms), LOWORD(ms), HIWORD(ls), LOWORD(ls)};
    int last = 3;
    while (last > 1 && fields[last] == 0) last--;
    std::string out;
    for (int i = 0; i <= last; i++) {
        if (i) out += '.';
        out += std::to_string(fields[i]);
    }
    return out;
}

std::string FileVersionOf(const std::wstring& path) {
    DWORD size = GetFileVersionInfoSizeW(path.c_str(), nullptr);
    if (!size) return {};
    std::vector<BYTE> data(size);
    if (!GetFileVersionInfoW(path.c_str(), 0, size, data.data())) return {};
    VS_FIXEDFILEINFO* info = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(data.data(), L"\\", reinterpret_cast<void**>(&info), &len) || !info || len < sizeof(*info))
        return {};
    if (info->dwSignature != 0xFEEF04BD) return {};
    return FormatVersion(info->dwFileVersionMS, info->dwFileVersionLS);
}

// The layer runs as its own exe, so its version is the first loaded module named like one of the known layers.
std::string LayerVersion(const std::string& layerName) {
    std::vector<std::wstring> wanted{L"larp.exe", L"vodka.exe", L"darner.exe", L"victory.exe", L"foxhound.exe"};
    std::vector<std::pair<std::string, std::wstring>> modules;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me = {};
        me.dwSize = sizeof(me);
        for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me))
            modules.emplace_back(Lower(Narrow(me.szModule)), std::wstring(me.szExePath));
        CloseHandle(snap);
    }
    if (modules.empty()) {
        wchar_t path[MAX_PATH] = {};
        if (GetModuleFileNameW(nullptr, path, ARRAYSIZE(path)))
            modules.emplace_back(Lower(Narrow(path)).substr(Lower(Narrow(path)).find_last_of("\\") + 1), path);
    }
    std::string lowerLayer = Lower(layerName);
    for (const auto& [base, path] : modules) {
        std::string version = FileVersionOf(path);
        if (version.empty()) continue;
        if (std::find(wanted.begin(), wanted.end(), Widen(base)) != wanted.end()) return version;
        if (!lowerLayer.empty() && base.rfind(lowerLayer, 0) == 0) return version;
    }
    return {};
}

std::string GameBuild() {
    if (!vhapi::getGameVersion) return {};
    uint32_t stamp = vhapi::getGameVersion();
    if (stamp == kSeriesBuild) return "1.0.2.1";
    char buf[16];
    snprintf(buf, sizeof buf, "0x%08X", stamp);
    return buf;
}

}  // namespace

LayerInfo DetectLayer() {
    LayerInfo info;
    if (vhapi::getLayerName) {
        char buf[256] = {};
        vhapi::getLayerName(buf, sizeof buf);
        info.detail = buf;
        size_t cut = info.detail.find(" (");
        info.name = info.detail.substr(0, cut == std::string::npos ? info.detail.size() : cut);
    }
    info.version = LayerVersion(info.name);
    info.gameBuild = GameBuild();
    return info;
}
