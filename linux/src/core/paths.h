#pragma once

#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <string>
#include <vector>

namespace tm_linux {

struct AppPaths {
    std::filesystem::path config_dir;   // $XDG_CONFIG_HOME/trafficmonitor or ~/.config/trafficmonitor
    std::filesystem::path data_dir;     // $XDG_DATA_HOME/trafficmonitor or ~/.local/share/trafficmonitor
    std::filesystem::path system_data;  // /usr/share/trafficmonitor
    std::filesystem::path autostart_dir;  // $XDG_CONFIG_HOME/autostart or ~/.config/autostart
};

// Resolves XDG paths using environment variables (HOME, XDG_CONFIG_HOME, XDG_DATA_HOME).
AppPaths ResolveAppPaths();

// Ensures config_dir and data_dir exist on disk.
bool EnsureUserDirectories(const AppPaths& paths);

// Returns candidate directories for skins (user data dir, system dir, optional extra fallback).
std::vector<std::filesystem::path> SkinSearchDirs(
    const AppPaths& paths,
    const std::filesystem::path& extra_fallback = {});

// Returns candidate directories for language .ini files.
std::vector<std::filesystem::path> LanguageSearchDirs(
    const AppPaths& paths,
    const std::filesystem::path& extra_fallback = {});

// Lists all valid skin directories (containing skin.xml or skin.ini) across search dirs.
std::vector<std::filesystem::path> DiscoverSkins(
    const std::vector<std::filesystem::path>& search_dirs);

// Lists all .ini language files across search dirs.
std::vector<std::filesystem::path> DiscoverLanguages(
    const std::vector<std::filesystem::path>& search_dirs);

}  // namespace tm_linux
