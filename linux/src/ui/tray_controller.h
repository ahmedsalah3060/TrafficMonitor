#pragma once

#include "core/alert_engine.h"
#include "core/app_config.h"
#include "core/app_history_store.h"
#include "core/history_store.h"
#include "core/lang_loader.h"
#include "core/paths.h"
#include "core/plugin_manager.h"
#include "core/skin_loader.h"
#include "core/update_checker.h"
#include "platform/dbus_service.h"
#include "platform/fullscreen_detector.h"
#include "platform/hotkey_manager.h"
#include "platform/macos_menubar_helper.h"
#include "telemetry/hwmon_monitor.h"
#include "telemetry/net_monitor.h"
#include "telemetry/process_net_monitor.h"
#include "telemetry/sys_monitor.h"
#include "ui/autostart.h"
#include "ui/floating_window.h"
#include "ui/process_traffic_dialog.h"
#include "ui/taskbar_window.h"

#include <QElapsedTimer>
#include <QMenu>
#include <QObject>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QTimer>

#include <cstdint>
#ifndef Q_MOC_RUN
#include <filesystem>
#endif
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

public slots:
    void ShowOptionsDialog(int initial_tab = 0);
    void ShowSkinDialog();
    void ShowIconSelectDialog();
    void ShowConnectionDetailsDialog();
    void ShowProcessTrafficDialog();
    void ShowHistoryDialog(int initial_tab = 0);
    void OpenTaskManager();
    void CheckForUpdates(bool user_initiated = true);
    void ShowAboutDialog();

private slots:
    void OnTick();
    void OnHotkeyTriggered(HotkeyAction action);
    void ShowContextMenu(const QPoint& global_pos);

private:
    void SyncTaskbarIntegration();
    void UpdateMacosMenubar(const MonitorSnapshot& snap);
    void ExecuteDoubleClickAction(DoubleClickAction action);
    void ApplyConfig(const AppConfig& new_config);
    void RefreshTrayIcon();
    void RegisterHotkeys();
    void SendDesktopNotification(const QString& title, const QString& body);
    void RebuildMenu();
    void ApplySkinByName(const std::string& skin_name);
    void ApplyLanguageByFile(const std::string& lang_filename);
    void SelectInterface(const std::string& iface);

    AppPaths paths_;
    std::filesystem::path fallback_assets_root_;
    AutostartManager autostart_;
    std::filesystem::path config_path_;
    AppConfig config_;

    NetMonitor net_monitor_;
    ProcessNetMonitor process_net_monitor_;
    ProcessTrafficSnapshot last_process_snap_;
    SysMonitor sys_monitor_;
    HwmonMonitor hwmon_monitor_;
    HistoryStore history_store_;
    AppHistoryStore app_history_store_;
    PluginManager plugin_manager_;
    AlertEngine alert_engine_;
    UpdateChecker update_checker_;
    bool update_check_user_initiated_ = false;
    std::filesystem::path history_path_;
    std::filesystem::path app_history_path_;

    std::vector<std::filesystem::path> available_skins_;
    std::vector<std::filesystem::path> available_langs_;

    SkinData current_skin_;
    LanguagePack current_lang_;

    FloatingWindow window_;
    TaskbarWindow taskbar_window_;
    QPointer<ProcessTrafficDialog> process_dialog_;
    DbusTelemetryService dbus_service_;
    FullscreenDetector fullscreen_detector_;
    HotkeyManager hotkey_manager_;
    MacosMenubarHelper macos_menubar_;
    bool hidden_by_fullscreen_ = false;
    bool use_xfce_native_panel_ = false;
    QSystemTrayIcon tray_icon_;
    QMenu menu_;
    QTimer poll_timer_;
    QElapsedTimer elapsed_;

    int64_t start_epoch_sec_ = 0;
    uint64_t session_rx_bytes_ = 0;
    uint64_t session_tx_bytes_ = 0;
    uint64_t pending_rx_bytes_ = 0;
    uint64_t pending_tx_bytes_ = 0;
    int ticks_since_save_ = 0;
};

}  // namespace tm_linux
