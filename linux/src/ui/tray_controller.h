#pragma once

#include "core/history_store.h"
#include "core/lang_loader.h"
#include "core/paths.h"
#include "core/skin_loader.h"
#include "telemetry/hwmon_monitor.h"
#include "telemetry/net_monitor.h"
#include "telemetry/sys_monitor.h"
#include "ui/autostart.h"
#include "ui/floating_window.h"

#include <QElapsedTimer>
#include <QMenu>
#include <QObject>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QTimer>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace tm_linux {

class TrayController : public QObject {
    Q_OBJECT

public:
    explicit TrayController(const AppPaths& paths,
                            std::filesystem::path fallback_assets_root = {},
                            QObject* parent = nullptr);
    ~TrayController() override;

    void Start();
    void SaveState();

private slots:
    void OnTick();
    void ShowContextMenu(const QPoint& global_pos);
    void ShowHistoryDialog();
    void ShowAboutDialog();

private:
    void RebuildMenu();
    void ApplySkinByName(const std::string& skin_name);
    void ApplyLanguageByFile(const std::string& lang_filename);
    void SelectInterface(const std::string& iface);
    QIcon BuildAppIcon() const;

    AppPaths paths_;
    std::filesystem::path fallback_assets_root_;
    AutostartManager autostart_;
    std::unique_ptr<QSettings> settings_;

    NetMonitor net_monitor_;
    SysMonitor sys_monitor_;
    HwmonMonitor hwmon_monitor_;
    HistoryStore history_store_;
    std::filesystem::path history_path_;

    std::vector<std::filesystem::path> available_skins_;
    std::vector<std::filesystem::path> available_langs_;
    std::string active_skin_name_;
    std::string active_lang_file_;
    std::string selected_interface_;

    SkinData current_skin_;
    LanguagePack current_lang_;

    FloatingWindow window_;
    QSystemTrayIcon tray_icon_;
    QMenu menu_;
    QTimer poll_timer_;
    QElapsedTimer elapsed_;

    uint64_t pending_rx_bytes_ = 0;
    uint64_t pending_tx_bytes_ = 0;
    int ticks_since_save_ = 0;
};

}  // namespace tm_linux
