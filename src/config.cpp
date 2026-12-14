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

bool ValidAppId(const std::string& id) {
    if (id.size() < 17 || id.size() > 20) return false;
    for (unsigned char c : id)
        if (!isdigit(c)) return false;
    return true;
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
    c.showClock = ReadInt(iniPath, L"showClock", c.showClock ? 1 : 0) != 0;
    c.showPlaytime = ReadInt(iniPath, L"showPlaytime", c.showPlaytime ? 1 : 0) != 0;
    c.showProgress = ReadInt(iniPath, L"showProgress", c.showProgress ? 1 : 0) != 0;
    c.noticeAtStart = ReadInt(iniPath, L"noticeAtStart", c.noticeAtStart ? 1 : 0) != 0;
    return c;
}
