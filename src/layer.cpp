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

// Lower case, letters and digits only: how the aliases in layers.inc are written.
std::string Normalize(const std::string& text) {
    std::string out;
    for (unsigned char c : text)
        if (isalnum(c)) out += static_cast<char>(tolower(c));
    return out;
}

std::wstring MainModulePath() {
    wchar_t path[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, path, ARRAYSIZE(path))) return {};
    return path;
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

// ViceHook's line reads "larp (larp.exe; game image larp-image-....dll)": the exe named in the parenthesis is the
// one the layer runs as, and a fork names its own there.
std::wstring LayerExeFrom(const std::string& detail) {
    size_t open = detail.find('(');
    if (open == std::string::npos) return {};
    size_t close = detail.find_first_of(";)", open);
    std::string name = detail.substr(open + 1, close == std::string::npos ? close : close - open - 1);
    while (!name.empty() && name.front() == ' ') name.erase(0, 1);
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return Widen(name);
}

std::string VersionOf(const std::wstring& base) {
    for (const auto& [module, path] : LoadedModules()) {
        if (_wcsicmp(module.c_str(), base.c_str()) != 0) continue;
        std::string version = FileVersionOf(path);
        if (version.empty()) version = VersionFromLauncher(path);
        if (!version.empty()) return version;
    }
    return {};
}

std::string LayerVersion(const std::string& detail) {
    const std::wstring named = LayerExeFrom(detail);
    if (!named.empty()) {
        std::string version = VersionOf(named);
        if (!version.empty()) return version;
    }
    for (const wchar_t* exe : kLayerExes) {
        std::string version = VersionOf(exe);
        if (!version.empty()) return version;
    }
    return {};
}

// What the plugin can see of the runtime: the path of the exe it runs in, whose folder is usually named after the
// fork, and ViceHook's layer line, which names the layer's exe and the game image. The table is longest alias first,
// so the most specific name wins: a fork's own name before the layer family, and VODKA before the larp image it maps.
const LayerLink* FindLayerLink(const std::string& detail) {
    const std::string seen[] = {Normalize(Narrow(MainModulePath())), Normalize(detail)};
    for (unsigned i = 0; i < kLayerLinkCount; i++)
        for (const std::string& text : seen)
            if (text.find(kLayerLinks[i].alias) != std::string::npos) return &kLayerLinks[i];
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
    info.version = LayerVersion(info.detail);
    info.gameBuild = GameBuild();
    return info;
}
