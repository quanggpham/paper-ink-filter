#include "settings.h"

#include <windows.h>

#include <algorithm>
#include <string>

Settings loadSettings(const std::filesystem::path& dir) {
    const std::filesystem::path file = dir / "settings.ini";
    auto read = [&](const wchar_t* key, int fallback, int max) {
        const int value = static_cast<int>(GetPrivateProfileIntW(L"app", key, fallback, file.c_str()));
        return std::clamp(value, 0, max);
    };
    const Settings defaults;
    return {read(L"warmth", defaults.warmth, 100), read(L"grain", defaults.grain, 24), read(L"guide", 0, 1) != 0};
}

bool saveSettings(const std::filesystem::path& dir, const Settings& s) {
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    const std::filesystem::path file = dir / "settings.ini";
    auto put = [&](const wchar_t* key, int value) {
        return WritePrivateProfileStringW(L"app", key, std::to_wstring(value).c_str(), file.c_str()) != 0;
    };
    return put(L"warmth", s.warmth) && put(L"grain", s.grain) && put(L"guide", s.guideShown);
}
