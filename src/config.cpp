#include "config.h"

#include <windows.h>

#include <cctype>

#include "app_id.h"

namespace {

std::string ReadString(const std::wstring& path, const wchar_t* key, const wchar_t* fallback) {
    wchar_t buf[512] = {};
    GetPrivateProfileStringW(L"discord", key, fallback, buf, ARRAYSIZE(buf), path.c_str());
    return Narrow(buf);
}

int ReadInt(const std::wstring& path, const wchar_t* key, int fallback) {
    return static_cast<int>(GetPrivateProfileIntW(L"discord", key, fallback, path.c_str()));
}

}  // namespace

std::wstring Widen(const std::string& utf8) {
    if (utf8.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
}

std::string Narrow(const std::wstring& wide) {
    if (wide.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring ModsFolder() {
    HMODULE hook = GetModuleHandleW(L"ViceHook.dll");
    if (!hook) return {};
    wchar_t path[MAX_PATH] = {};
    if (!GetModuleFileNameW(hook, path, ARRAYSIZE(path))) return {};
    std::wstring folder = path;
    size_t slash = folder.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return {};
    return folder.substr(0, slash);
}

// "12:30" or "12" (hours:minutes, or whole hours): the time played before this plugin was installed.
int ParsePlayedBefore(const std::string& text) {
    if (text.empty()) return 0;
    const size_t colon = text.find(':');
    const std::string hours = colon == std::string::npos ? text : text.substr(0, colon);
    int total = atoi(hours.c_str()) * 60;
    if (colon != std::string::npos) total += atoi(text.c_str() + colon + 1);
    return total > 0 ? total : 0;
}

bool ValidAppId(const std::string& id) {
    if (id.size() < 17 || id.size() > 20) return false;
    for (unsigned char c : id)
        if (!isdigit(c)) return false;
    return true;
}

namespace {

std::wstring FolderOf(HMODULE module) {
    if (!module) return {};
    wchar_t path[MAX_PATH] = {};
    if (!GetModuleFileNameW(module, path, ARRAYSIZE(path))) return {};
    std::wstring folder = path;
    size_t slash = folder.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return {};
    return folder.substr(0, slash);
}

bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool Lower(std::wstring text, std::wstring& lower) {
    lower = text;
    for (wchar_t& c : lower) c = static_cast<wchar_t>(towlower(c));
    return true;
}

// An older ViceHook copies its plugins to %TEMP%\ViceHook and loads them from there: that folder is not where a
// player's settings belong.
bool InTempFolder(const std::wstring& folder) {
    wchar_t temp[MAX_PATH] = {};
    if (!GetTempPathW(ARRAYSIZE(temp), temp)) return false;
    std::wstring a, b;
    Lower(folder, a);
    Lower(temp, b);
    return a.rfind(b, 0) == 0;
}

}  // namespace

std::wstring ConfigFolder(HMODULE self) {
    const std::wstring hook = ModsFolder();
    const std::wstring besideAsi = FolderOf(self);
    const std::wstring ini = L"\\GTA6RPC.ini";
    if (!besideAsi.empty() && Exists(besideAsi + ini)) return besideAsi;
    if (!besideAsi.empty() && besideAsi != hook && !InTempFolder(besideAsi)) return besideAsi;
    if (!hook.empty()) return hook;
    return besideAsi;
}

Config LoadConfig(const std::wstring& iniPath) {
    Config c;
    c.clientId = ReadString(iniPath, L"clientId", L"");
    if (!ValidAppId(c.clientId)) {
        // Nothing usable in the ini: fall back to the application this build shipped with, if it shipped with one.
        c.clientId = ValidAppId(GTA6RPC_APP_ID) ? GTA6RPC_APP_ID : "";
        c.clientIdFromBuild = !c.clientId.empty();
    }
    c.largeImage = ReadString(iniPath, L"largeImage", L"gta6");
    c.smallImage = ReadString(iniPath, L"smallImage", L"");
    c.refreshSeconds = ReadInt(iniPath, L"refreshSeconds", c.refreshSeconds);
    if (c.refreshSeconds < 5) c.refreshSeconds = 5;
    c.playedBeforeMinutes = ParsePlayedBefore(ReadString(iniPath, L"playedBefore", L"0"));
    c.showClock = ReadInt(iniPath, L"showClock", c.showClock ? 1 : 0) != 0;
    c.showPlaytime = ReadInt(iniPath, L"showPlaytime", c.showPlaytime ? 1 : 0) != 0;
    c.showProgress = ReadInt(iniPath, L"showProgress", c.showProgress ? 1 : 0) != 0;
    c.noticeAtStart = ReadInt(iniPath, L"noticeAtStart", c.noticeAtStart ? 1 : 0) != 0;
    return c;
}
