#include "core/paths.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <vector>

#ifdef __APPLE__
#include <cstdint>
#include <mach-o/dyld.h>
#endif

namespace tm_linux {
namespace {

std::string GetEnvString(const char* name) {
    const char* val = std::getenv(name);
    return (val != nullptr) ? std::string(val) : std::string();
}

std::filesystem::path HomeDir() {
    std::string home = GetEnvString("HOME");
    if (!home.empty()) {
        return std::filesystem::path(home);
    }
    return std::filesystem::path("/tmp");
}

#ifdef __APPLE__
std::filesystem::path BundleResourcesDir() {
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size > 0) {
        std::vector<char> buf(size);
        if (_NSGetExecutablePath(buf.data(), &size) == 0) {
            std::error_code ec;
            std::filesystem::path exe_path = std::filesystem::weakly_canonical(buf.data(), ec);
            if (ec || exe_path.empty()) {
                exe_path = std::filesystem::path(buf.data());
            }
            return exe_path.parent_path().parent_path() / "Resources";
        }
    }
    return std::filesystem::path("/Applications/TrafficMonitor.app/Contents/Resources");
}
#endif

}  // namespace

AppPaths ResolveAppPaths() {
    AppPaths paths;
    const std::filesystem::path home = HomeDir();
    const std::string xdg_config = GetEnvString("XDG_CONFIG_HOME");
    const std::string xdg_data = GetEnvString("XDG_DATA_HOME");

#ifdef __APPLE__
    const std::filesystem::path app_support =
        home / "Library" / "Application Support" / "TrafficMonitor";

    paths.config_dir = (!xdg_config.empty() && xdg_config[0] == '/')
                           ? (std::filesystem::path(xdg_config) / "trafficmonitor")
                           : app_support;
    paths.data_dir = (!xdg_data.empty() && xdg_data[0] == '/')
                         ? (std::filesystem::path(xdg_data) / "trafficmonitor")
                         : app_support;
    paths.system_data = BundleResourcesDir();
    paths.autostart_dir = home / "Library" / "LaunchAgents";
#else
    const std::filesystem::path config_base =
        (!xdg_config.empty() && xdg_config[0] == '/') ? std::filesystem::path(xdg_config)
                                                      : (home / ".config");

    const std::filesystem::path data_base =
        (!xdg_data.empty() && xdg_data[0] == '/') ? std::filesystem::path(xdg_data)
                                                  : (home / ".local" / "share");

    paths.config_dir = config_base / "trafficmonitor";
    paths.data_dir = data_base / "trafficmonitor";
    paths.system_data = std::filesystem::path("/usr/share/trafficmonitor");
    paths.autostart_dir = config_base / "autostart";
#endif
    return paths;
}

bool EnsureUserDirectories(const AppPaths& paths) {
    std::error_code ec;
    std::filesystem::create_directories(paths.config_dir, ec);
    if (ec) {
        return false;
    }
    std::filesystem::create_directories(paths.data_dir, ec);
    return !ec;
}

std::vector<std::filesystem::path> SkinSearchDirs(
    const AppPaths& paths,
    const std::filesystem::path& extra_fallback) {
    std::vector<std::filesystem::path> dirs;
    dirs.push_back(paths.data_dir / "skins");
    dirs.push_back(paths.system_data / "skins");
    if (!extra_fallback.empty()) {
        dirs.push_back(extra_fallback);
    }
    return dirs;
}

std::vector<std::filesystem::path> LanguageSearchDirs(
    const AppPaths& paths,
    const std::filesystem::path& extra_fallback) {
    std::vector<std::filesystem::path> dirs;
    dirs.push_back(paths.data_dir / "language");
    dirs.push_back(paths.system_data / "language");
    if (!extra_fallback.empty()) {
        dirs.push_back(extra_fallback);
    }
    return dirs;
}

std::vector<std::filesystem::path> DiscoverSkins(
    const std::vector<std::filesystem::path>& search_dirs) {
    std::vector<std::filesystem::path> result;
    std::set<std::string> seen_names;

    for (const auto& base : search_dirs) {
        std::error_code ec;
        if (!std::filesystem::is_directory(base, ec)) {
            continue;
        }
        std::vector<std::filesystem::path> entries;
        for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
            if (ec) {
                break;
            }
            if (entry.is_directory(ec)) {
                entries.push_back(entry.path());
            }
        }
        std::sort(entries.begin(), entries.end());
        for (const auto& dir : entries) {
            const bool has_xml = std::filesystem::is_regular_file(dir / "skin.xml", ec);
            const bool has_ini = std::filesystem::is_regular_file(dir / "skin.ini", ec);
            if (!has_xml && !has_ini) {
                continue;
            }
            const std::string name = dir.filename().string();
            if (seen_names.insert(name).second) {
                result.push_back(dir);
            }
        }
    }
    return result;
}

std::vector<std::filesystem::path> DiscoverLanguages(
    const std::vector<std::filesystem::path>& search_dirs) {
    std::vector<std::filesystem::path> result;
    std::set<std::string> seen_names;

    for (const auto& base : search_dirs) {
        std::error_code ec;
        if (!std::filesystem::is_directory(base, ec)) {
            continue;
        }
        std::vector<std::filesystem::path> entries;
        for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
            if (ec) {
                break;
            }
            if (entry.is_regular_file(ec) && entry.path().extension() == ".ini") {
                entries.push_back(entry.path());
            }
        }
        std::sort(entries.begin(), entries.end());
        for (const auto& file : entries) {
            const std::string name = file.filename().string();
            if (seen_names.insert(name).second) {
                result.push_back(file);
            }
        }
    }
    return result;
}

}  // namespace tm_linux
