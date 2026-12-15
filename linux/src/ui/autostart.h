#pragma once

#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <string>

namespace tm_linux {

class AutostartManager {
public:
    explicit AutostartManager(std::filesystem::path autostart_dir);

    bool IsEnabled() const;
    bool SetEnabled(bool enabled, const std::string& exec_path = "/usr/bin/trafficmonitor") const;
    std::filesystem::path DesktopFilePath() const;

private:
    std::filesystem::path autostart_dir_;
};

}  // namespace tm_linux
