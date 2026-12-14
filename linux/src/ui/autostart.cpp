#include "ui/autostart.h"

#include <fstream>
#include <utility>

namespace tm_linux {

AutostartManager::AutostartManager(std::filesystem::path autostart_dir)
    : autostart_dir_(std::move(autostart_dir)) {}

std::filesystem::path AutostartManager::DesktopFilePath() const {
    return autostart_dir_ / "trafficmonitor.desktop";
}

bool AutostartManager::IsEnabled() const {
    std::error_code ec;
    return std::filesystem::is_regular_file(DesktopFilePath(), ec);
}

bool AutostartManager::SetEnabled(bool enabled, const std::string& exec_path) const {
    const auto path = DesktopFilePath();
    std::error_code ec;
    if (!enabled) {
        if (!std::filesystem::exists(path, ec)) {
            return true;
        }
        return std::filesystem::remove(path, ec) && !ec;
    }

    std::filesystem::create_directories(autostart_dir_, ec);
    if (ec) {
        return false;
    }

    std::ofstream ofs(path, std::ios::trunc);
    if (!ofs.is_open()) {
        return false;
    }

    ofs << "[Desktop Entry]\n"
        << "Type=Application\n"
        << "Name=TrafficMonitor\n"
        << "Comment=Network speed and hardware monitor\n"
        << "Exec=" << exec_path << "\n"
        << "Icon=trafficmonitor\n"
        << "Terminal=false\n"
        << "Categories=Utility;System;Monitor;\n"
        << "X-GNOME-Autostart-enabled=true\n";
    return ofs.good();
}

}  // namespace tm_linux
