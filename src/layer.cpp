#include "layer.h"

#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "config.h"
#include "layers.inc"
#include "vhapi.h"

namespace {

constexpr uint32_t kSeriesBuild = 1794606036u;  // game_scarlett_master.exe, version 1.0.2.1

// Each layer runs the game as its own exe, so that module carries the version to report.
const wchar_t* const kLayerExes[] = {L"vodka.exe", L"larp.exe", L"darner.exe", L"victory.exe", L"foxhound.exe"};

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return text;
}

// <major>.<minor>.<build>[.<revision>], a zero revision dropped: 0.7.0.0 -> "0.7.0". The build field stays even
// when it is 0, because that is how the projects write their own versions.
std::string FormatVersion(DWORD ms, DWORD ls) {
    const DWORD fields[4] = {HIWORD(ms), LOWORD(ms), HIWORD(ls), LOWORD(ls)};
    int last = 2;
    if (fields[3] != 0) last = 3;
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

// vodka.exe carries no version resource; the launcher beside it does, and it is the same release.
std::string VersionFromLauncher(const std::wstring& exePath) {
    size_t slash = exePath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return {};
    const std::wstring pattern = exePath.substr(0, slash + 1) + L"*-launcher.exe";
    WIN32_FIND_DATAW found = {};
    HANDLE search = FindFirstFileW(pattern.c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return {};
    std::string version = FileVersionOf(exePath.substr(0, slash + 1) + found.cFileName);
    FindClose(search);
    return version;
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

std::string LayerVersion() {
    const auto modules = LoadedModules();
    for (const wchar_t* exe : kLayerExes) {
        for (const auto& [base, path] : modules) {
            if (_wcsicmp(base.c_str(), exe) != 0) continue;
            std::string version = FileVersionOf(path);
            if (version.empty()) version = VersionFromLauncher(path);
            if (!version.empty()) return version;
        }
    }
    return {};
}

const LayerLink* FindLayerLink(const std::string& detail) {
    const std::string lower = Lower(detail);
    for (const LayerLink& link : kLayerLinks)
        if (lower.find(link.key) != std::string::npos) return &link;
    return nullptr;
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
    if (const LayerLink* link = FindLayerLink(info.detail)) {
        info.label = link->label;
        info.url = link->url;
    }
    info.version = LayerVersion();
    info.gameBuild = GameBuild();
    return info;
}
