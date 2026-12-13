#include "layer.h"

#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "config.h"
#include "vhapi.h"

namespace {

constexpr uint32_t kSeriesBuild = 1794606036u;  // game_scarlett_master.exe, version 1.0.2.1

// Every layer runs the game as its own exe, so the version to report is the one of that module.
const wchar_t* const kLayerExes[] = {L"larp.exe", L"vodka.exe", L"darner.exe", L"victory.exe", L"foxhound.exe"};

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

std::vector<std::pair<std::wstring, std::wstring>> LoadedModules() {
    std::vector<std::pair<std::wstring, std::wstring>> modules;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W entry = {};
        entry.dwSize = sizeof(entry);
        for (BOOL ok = Module32FirstW(snap, &entry); ok; ok = Module32NextW(snap, &entry))
            modules.emplace_back(entry.szModule, entry.szExePath);
        CloseHandle(snap);
    }
    if (modules.empty()) {
        wchar_t path[MAX_PATH] = {};
        if (GetModuleFileNameW(nullptr, path, ARRAYSIZE(path))) {
            std::wstring full = path;
            size_t slash = full.find_last_of(L"\\/");
            modules.emplace_back(slash == std::wstring::npos ? full : full.substr(slash + 1), path);
        }
    }
    return modules;
}

std::string LayerVersion(const std::string& layerName) {
    const std::wstring wantPrefix = Widen(layerName);
    for (const auto& [base, path] : LoadedModules()) {
        std::string version = FileVersionOf(path);
        if (version.empty()) continue;
        for (const wchar_t* exe : kLayerExes)
            if (_wcsicmp(base.c_str(), exe) == 0) return version;
        if (!wantPrefix.empty() && _wcsnicmp(base.c_str(), wantPrefix.c_str(), wantPrefix.size()) == 0) return version;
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
