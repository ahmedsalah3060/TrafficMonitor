#include "ui/autostart.h"

#ifdef __APPLE__
#include <QCoreApplication>
#endif

#include <fstream>
#include <utility>

namespace tm_linux {

#ifdef __APPLE__
namespace {

std::string EscapeXml(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char ch : input) {
        switch (ch) {
            case '&':
                out += "&amp;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '"':
                out += "&quot;";
                break;
            case '\'':
                out += "&apos;";
                break;
            default:
                out += ch;
                break;
        }
    }
    return out;
}

}  // namespace
#endif

AutostartManager::AutostartManager(std::filesystem::path autostart_dir)
    : autostart_dir_(std::move(autostart_dir)) {}

std::filesystem::path AutostartManager::DesktopFilePath() const {
#ifdef __APPLE__
    return autostart_dir_ / "io.github.ahmedsalah3060.trafficmonitor.plist";
#else
    return autostart_dir_ / "trafficmonitor.desktop";
#endif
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

#ifdef __APPLE__
    std::string resolved_exec = exec_path;
    if (resolved_exec.empty() || resolved_exec == "/usr/bin/trafficmonitor") {
        const std::string app_path = QCoreApplication::applicationFilePath().toStdString();
        if (!app_path.empty()) {
            resolved_exec = app_path;
        }
    }
    ofs << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
           "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        << "<plist version=\"1.0\">\n"
        << "<dict>\n"
        << "    <key>Label</key>\n"
        << "    <string>io.github.ahmedsalah3060.trafficmonitor</string>\n"
        << "    <key>ProgramArguments</key>\n"
        << "    <array>\n"
        << "        <string>" << EscapeXml(resolved_exec) << "</string>\n"
        << "    </array>\n"
        << "    <key>RunAtLoad</key>\n"
        << "    <true/>\n"
        << "</dict>\n"
        << "</plist>\n";
#else
    ofs << "[Desktop Entry]\n"
        << "Type=Application\n"
        << "Name=TrafficMonitor\n"
        << "Comment=Network speed and hardware monitor\n"
        << "Exec=" << exec_path << "\n"
        << "Icon=trafficmonitor\n"
        << "Terminal=false\n"
        << "Categories=Utility;System;Monitor;\n"
        << "X-GNOME-Autostart-enabled=true\n";
#endif
    return ofs.good();
}

}  // namespace tm_linux
