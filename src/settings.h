#pragma once
#include <filesystem>

struct Settings {
    int warmth = 60;
    int grain = 12;
    bool guideShown = false;
    bool operator==(const Settings&) const = default;
};

Settings loadSettings(const std::filesystem::path& dir);
bool saveSettings(const std::filesystem::path& dir, const Settings& s);
