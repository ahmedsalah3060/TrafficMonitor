#include "ui/tray_controller.h"

#include "core/url_guard.h"
#include "platform/xfce_panel_helper.h"
#include "ui/connection_details_dialog.h"
#include "ui/history_dialog.h"
#include "ui/icon_select_dialog.h"
#include "ui/options_dialog.h"
#include "ui/skin_dialog.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCursor>
#include <QDate>
#include <QDateTime>
#ifndef __APPLE__
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cctype>

namespace tm_linux {

namespace {

std::string LowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

}  // namespace

TrayController::TrayController(const AppPaths& paths,
                               std::filesystem::path fallback_assets_root,
                               QObject* parent)
    : QObject(parent),
      paths_(paths),
      fallback_assets_root_(std::move(fallback_assets_root)),
      autostart_(paths.autostart_dir),
      config_path_(paths.config_dir / "settings.ini"),
      update_checker_("1.86.0"),
      history_path_(paths.data_dir / "history_traffic.dat"),
      app_history_path_(paths.data_dir / "app_history_traffic.json"),
      start_epoch_sec_(QDateTime::currentSecsSinceEpoch()) {
    EnsureUserDirectories(paths_);

    config_.LoadFromFile(config_path_);
    config_.Clamp();
    history_store_.LoadFromFile(history_path_);
    app_history_store_.LoadFromFile(app_history_path_);

    std::vector<std::filesystem::path> plugin_dirs = {
        paths_.data_dir / "plugins",
#ifndef __APPLE__
        "/usr/lib/x86_64-linux-gnu/trafficmonitor/plugins",
        "/usr/lib/aarch64-linux-gnu/trafficmonitor/plugins",
        "/usr/lib/trafficmonitor/plugins",
#endif
    };
    const std::filesystem::path exe_dir =
        std::filesystem::path(QCoreApplication::applicationDirPath().toStdString());
    if (!exe_dir.empty()) {
        plugin_dirs.push_back(exe_dir / "plugins");
#ifdef __APPLE__
        plugin_dirs.push_back(exe_dir / ".." / "PlugIns" / "trafficmonitor");
#endif
    }
    plugin_manager_.LoadFromDirectories(plugin_dirs);
    for (const auto& p : plugin_manager_.ListPlugins()) {
        plugin_manager_.SetPluginEnabled(p.id, !config_.IsPluginDisabled(p.id));
    }

    const auto skin_dirs = SkinSearchDirs(
        paths_, fallback_assets_root_.empty() ? std::filesystem::path{}
                                              : (fallback_assets_root_ / "skins"));
    available_skins_ = DiscoverSkins(skin_dirs);

    const auto lang_dirs = LanguageSearchDirs(
        paths_, fallback_assets_root_.empty() ? std::filesystem::path{}
                                              : (fallback_assets_root_ / "language"));
    available_langs_ = DiscoverLanguages(lang_dirs);

    ApplyLanguageByFile(config_.language_file);
    ApplySkinByName(config_.skin_name);
    window_.ApplyConfig(config_);
    taskbar_window_.ApplyConfig(config_);
    taskbar_window_.SetLanguage(current_lang_);
    if (process_dialog_) {
        process_dialog_->UpdateConfig(config_);
    }

    if (config_.has_window_pos) {
        window_.move(config_.window_x, config_.window_y);
    }

    connect(&window_, &FloatingWindow::contextMenuRequested, this,
            &TrayController::ShowContextMenu);
    connect(&window_, &FloatingWindow::doubleClicked, this,
            [this]() { ExecuteDoubleClickAction(config_.double_click_action); });
    connect(&taskbar_window_, &TaskbarWindow::contextMenuRequested, this,
            &TrayController::ShowContextMenu);
    connect(&taskbar_window_, &TaskbarWindow::doubleClicked, this,
            [this]() { ExecuteDoubleClickAction(config_.taskbar_double_click_action); });
    connect(&taskbar_window_, &TaskbarWindow::xOffsetChanged, this, [this](int x_offset) {
        config_.taskbar_x_offset = x_offset;
        config_.SaveToFile(config_path_);
    });
    connect(&window_, &FloatingWindow::showMoreInfoToggled, this, [this](bool expanded) {
        config_.show_more_info = expanded;
        config_.SaveToFile(config_path_);
        RebuildMenu();
    });
    connect(&window_, &FloatingWindow::positionChanged, this, [this](const QPoint& pos) {
        config_.has_window_pos = true;
        config_.window_x = pos.x();
        config_.window_y = pos.y();
        config_.SaveToFile(config_path_);
    });

    RefreshTrayIcon();
    tray_icon_.setToolTip(QStringLiteral("TrafficMonitor"));

    connect(&tray_icon_, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger ||
                    reason == QSystemTrayIcon::DoubleClick) {
                    config_.show_floating_window = !window_.isVisible();
                    window_.setVisible(config_.show_floating_window);
                    if (config_.show_floating_window) {
                        window_.raise();
                    }
                    config_.SaveToFile(config_path_);
                    RebuildMenu();
                }
            });

    RebuildMenu();
    tray_icon_.setContextMenu(&menu_);

    connect(&hotkey_manager_, &HotkeyManager::hotkeyTriggered, this,
            &TrayController::OnHotkeyTriggered);
    RegisterHotkeys();

    connect(&dbus_service_, &DbusTelemetryService::PanelClicked, this, [this]() {
        const DoubleClickAction act =
            (config_.taskbar_double_click_action == DoubleClickAction::None)
                ? DoubleClickAction::OpenOptions
                : config_.taskbar_double_click_action;
        ExecuteDoubleClickAction(act);
    });
    use_xfce_native_panel_ = XfcePanelHelper::IsXfcePanelAvailable();
    if (MacosMenubarHelper::IsSupported()) {
        macos_menubar_.SetClickCallback([this](bool /*right_click*/) {
            ShowContextMenu(QCursor::pos());
        });
    }

    connect(&update_checker_, &UpdateChecker::checkFinished, this,
            [this](bool success, const UpdateReleaseInfo& info, const QString& err) {
                const bool interactive = update_check_user_initiated_;
                update_check_user_initiated_ = false;
                if (!success) {
                    if (interactive) {
                        QMessageBox::warning(
                            &window_, QStringLiteral("TrafficMonitor"),
                            QString::fromStdString(
                                current_lang_.GetClean("IDS_CHECK_UPDATE_FAILD",
                                                       "Check for update failed.")) +
                                "\n" + err);
                    }
                    return;
                }
                if (info.update_available) {
                    const QString msg =
                        QString("New version %1 detected, do you want to go to update?")
                            .arg(QString::fromStdString(info.tag_name));
                    if (QMessageBox::question(
                            &window_,
                            QString::fromStdString(
                                current_lang_.GetClean("IDS_VERSION_UPDATE", "Update Available")),
                            msg, QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
                        if (IsSafeExternalUrl(info.html_url)) {
                            QDesktopServices::openUrl(QUrl(QString::fromStdString(info.html_url)));
                        }
                    }
                } else if (interactive) {
                    QMessageBox::information(
                        &window_, QStringLiteral("TrafficMonitor"),
                        QString::fromStdString(
                            current_lang_.GetClean("IDS_ALREADY_UPDATED",
                                                   "Already updated to the latest version.")));
                }
            });

    poll_timer_.setInterval(config_.monitoring_interval_ms);
    connect(&poll_timer_, &QTimer::timeout, this, &TrayController::OnTick);
}

TrayController::~TrayController() {
    SaveState();
}

void TrayController::Start() {
    elapsed_.start();
    if (QSystemTrayIcon::isSystemTrayAvailable() && config_.show_notify_icon) {
        tray_icon_.show();
    }
    if (config_.show_floating_window) {
        window_.show();
        fullscreen_detector_.AddIgnoredWindow(static_cast<uint64_t>(window_.winId()));
    }
    dbus_service_.RegisterOnSessionBus();
    SyncTaskbarIntegration();
    OnTick();
    if (config_.check_updates_on_startup) {
        CheckForUpdates(false);
    }
    poll_timer_.start();
}

void TrayController::SyncTaskbarIntegration() {
    if (MacosMenubarHelper::IsSupported()) {
        // Native macOS menu bar status item (NSStatusItem)
        taskbar_window_.hide();
        macos_menubar_.SetVisible(config_.show_taskbar_window);
        return;
    }

    if (use_xfce_native_panel_) {
        // Native Kali / XFCE panel embedding via xfce4-genmon-plugin
        taskbar_window_.hide();
        if (config_.show_taskbar_window) {
            std::string font_desc;
            if (config_.use_custom_font && !config_.font_family.empty()) {
                const int pt = config_.taskbar_horizontal_arrange
                                   ? std::clamp(config_.font_size, 8, 13)
                                   : std::clamp(config_.font_size - 1, 7, 10);
                font_desc = config_.font_family + " " + std::to_string(pt);
            }
            const std::string exe_path = QCoreApplication::applicationFilePath().toStdString();
            const auto script = XfcePanelHelper::EnsureGenmonScript(paths_.data_dir, exe_path);
            if (!script.empty() &&
                XfcePanelHelper::EmbedInPanel(script, config_.monitoring_interval_ms,
                                              config_.taskbar_horizontal_arrange, font_desc)) {
                XfcePanelHelper::UpdatePanelSettings(config_.monitoring_interval_ms,
                                                     config_.taskbar_horizontal_arrange, font_desc);
                return;
            }
            // Fallback to overlay bar if XFCE panel embedding fails
            taskbar_window_.show();
            fullscreen_detector_.AddIgnoredWindow(static_cast<uint64_t>(taskbar_window_.winId()));
        } else if (XfcePanelHelper::IsEmbedded()) {
            XfcePanelHelper::RemoveFromPanel();
        }
        return;
    }

    taskbar_window_.setVisible(config_.show_taskbar_window);
    if (config_.show_taskbar_window) {
        fullscreen_detector_.AddIgnoredWindow(static_cast<uint64_t>(taskbar_window_.winId()));
    }
}

void TrayController::UpdateMacosMenubar(const MonitorSnapshot& snap) {
    if (!macos_menubar_.IsVisible()) {
        return;
    }
    std::vector<MacosMenubarItem> items;
    const QString pct = config_.hide_percent ? QString() : QStringLiteral("%");
    auto custom_lbl = [&](DisplayItem item, const QString& fallback) -> std::string {
        auto it = config_.display_text.find(item);
        if (it != config_.display_text.end() && !it->second.empty()) {
            return it->second;
        }
        return fallback.toStdString();
    };

    for (const auto& raw_item : config_.visible_items) {
        std::string item = raw_item;
        if (config_.swap_up_down) {
            if (item == "up") {
                item = "down";
            } else if (item == "down") {
                item = "up";
            }
        }

        MacosMenubarItem mi;
        if (item == "up") {
            mi.label = custom_lbl(DisplayItem::Up, QStringLiteral("↑"));
            mi.value = FloatingWindow::FormatSpeed(
                           snap.net.tx_bytes_per_sec, config_.unit_mode, config_.short_unit,
                           config_.hide_unit, config_.separate_value_unit_with_space)
                           .toStdString();
        } else if (item == "down") {
            mi.label = custom_lbl(DisplayItem::Down, QStringLiteral("↓"));
            mi.value = FloatingWindow::FormatSpeed(
                           snap.net.rx_bytes_per_sec, config_.unit_mode, config_.short_unit,
                           config_.hide_unit, config_.separate_value_unit_with_space)
                           .toStdString();
        } else if (item == "total_speed") {
            mi.label = custom_lbl(DisplayItem::TotalSpeed, QStringLiteral("↑↓"));
            const double tot = snap.net.tx_bytes_per_sec + snap.net.rx_bytes_per_sec;
            mi.value = FloatingWindow::FormatSpeed(tot, config_.unit_mode, config_.short_unit,
                                                   config_.hide_unit,
                                                   config_.separate_value_unit_with_space)
                           .toStdString();
        } else if (item == "cpu") {
            mi.label = custom_lbl(DisplayItem::Cpu, QStringLiteral("CPU"));
            mi.value = (QString::number(snap.sys.cpu_usage_percent, 'f', 0) + pct).toStdString();
        } else if (item == "memory") {
            mi.label = custom_lbl(
                DisplayItem::Memory,
                QString::fromStdString(current_lang_.GetClean("IDS_MEMORY_DISP", "MEM")));
            mi.value = FloatingWindow::FormatMemory(snap.sys.memory, config_.memory_display_mode,
                                                    config_.hide_percent)
                           .toStdString();
        } else if (item == "gpu_usage") {
            mi.label = custom_lbl(DisplayItem::GpuUsage, QStringLiteral("GPU"));
            mi.value = snap.hw.gpu_usage_percent.has_value()
                           ? (QString::number(*snap.hw.gpu_usage_percent, 'f', 0) + pct)
                                 .toStdString()
                           : "--";
        } else if (item == "hdd_usage") {
            mi.label = custom_lbl(DisplayItem::HddUsage, QStringLiteral("HDD"));
            mi.value = (QString::number(snap.sys.disk_usage_percent, 'f', 0) + pct).toStdString();
        } else if (item == "cpu_temperature") {
            mi.label = custom_lbl(DisplayItem::CpuTemp, QStringLiteral("CPU"));
            mi.value = snap.hw.cpu_temp_c.has_value()
                           ? (QString::number(*snap.hw.cpu_temp_c, 'f', 0) + "°C").toStdString()
                           : "--";
        } else if (item == "gpu_temperature") {
            mi.label = custom_lbl(DisplayItem::GpuTemp, QStringLiteral("GPU"));
            mi.value = snap.hw.gpu_temp_c.has_value()
                           ? (QString::number(*snap.hw.gpu_temp_c, 'f', 0) + "°C").toStdString()
                           : "--";
        } else if (item == "hdd_temperature") {
            mi.label = custom_lbl(DisplayItem::HddTemp, QStringLiteral("HDD"));
            mi.value = snap.hw.hdd_temp_c.has_value()
                           ? (QString::number(*snap.hw.hdd_temp_c, 'f', 0) + "°C").toStdString()
                           : "--";
        } else if (item == "main_board_temperature") {
            mi.label = custom_lbl(DisplayItem::MainBoardTemp, QStringLiteral("MBD"));
            mi.value = snap.hw.mainboard_temp_c.has_value()
                           ? (QString::number(*snap.hw.mainboard_temp_c, 'f', 0) + "°C")
                                 .toStdString()
                           : "--";
        } else if (item == "cpu_freq") {
            mi.label = custom_lbl(DisplayItem::CpuFreq, QStringLiteral("Freq"));
            mi.value = (QString::number(snap.sys.cpu_freq_mhz / 1000.0, 'f', 2) + " GHz")
                           .toStdString();
        } else if (item == "today_traffic") {
            mi.label = custom_lbl(DisplayItem::TodayTraffic, QStringLiteral("Today"));
            mi.value = FloatingWindow::FormatTrafficKib(snap.today_total_kib).toStdString();
        } else {
            continue;
        }
        items.push_back(std::move(mi));
    }

    for (const auto& pi : snap.plugin_items) {
        items.push_back(MacosMenubarItem{pi.label, pi.value});
    }

    const std::string tooltip =
        config_.show_tool_tip
            ? FloatingWindow::BuildMonitorTooltip(snap, config_, current_lang_).toStdString()
            : std::string{};
    macos_menubar_.UpdateDisplay(items, config_.taskbar_horizontal_arrange, tooltip);
}

void TrayController::SaveState() {
    if (pending_rx_bytes_ >= 1024 || pending_tx_bytes_ >= 1024) {
        const QDate today = QDate::currentDate();
        const uint64_t up_kib = pending_tx_bytes_ / 1024;
        const uint64_t down_kib = pending_rx_bytes_ / 1024;
        pending_tx_bytes_ %= 1024;
        pending_rx_bytes_ %= 1024;
        history_store_.AddTraffic(today.year(), today.month(), today.day(), up_kib, down_kib);
    }
    history_store_.SaveToFile(history_path_);
    app_history_store_.SaveToFile(app_history_path_);
    config_.SaveToFile(config_path_);
}

void TrayController::RefreshTrayIcon() {
    const QIcon icon = IconSelectDialog::RenderTrayIcon(config_.notify_icon_style, 64);
    QApplication::setWindowIcon(icon);
    tray_icon_.setIcon(icon);
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        tray_icon_.setVisible(config_.show_notify_icon);
    }
}

void TrayController::ExecuteDoubleClickAction(DoubleClickAction action) {
    switch (action) {
        case DoubleClickAction::OpenConnectionDetails:
            ShowConnectionDetailsDialog();
            break;
        case DoubleClickAction::OpenHistory:
            ShowHistoryDialog();
            break;
        case DoubleClickAction::ShowMoreInfo:
            config_.show_more_info = !window_.ShowMoreInfo();
            window_.SetShowMoreInfo(config_.show_more_info);
            config_.SaveToFile(config_path_);
            RebuildMenu();
            break;
        case DoubleClickAction::OpenOptions:
            ShowOptionsDialog(0);
            break;
        case DoubleClickAction::OpenTaskManager:
            OpenTaskManager();
            break;
        case DoubleClickAction::ChangeSkin:
            ShowSkinDialog();
            break;
        case DoubleClickAction::None:
            break;
    }
}

void TrayController::OpenTaskManager() {
#ifdef __APPLE__
    QProcess::startDetached(QStringLiteral("open"),
                            {QStringLiteral("-a"), QStringLiteral("Activity Monitor")});
#else
    const char* candidates[] = {
        "plasma-systemmonitor", "gnome-system-monitor", "xfce4-taskmanager",
        "mate-system-monitor",  "lxtask",               "qps",
        "ksysguard",            "missioncenter",        "resources",
    };
    for (const char* cmd : candidates) {
        const QString path = QStandardPaths::findExecutable(QString::fromLatin1(cmd));
        if (!path.isEmpty()) {
            QProcess::startDetached(path, {});
            return;
        }
    }
#endif
}

void TrayController::ApplyConfig(const AppConfig& new_config) {
    const std::string prev_lang = config_.language_file;
    const std::string prev_skin = config_.skin_name;
    config_ = new_config;
    config_.Clamp();

    if (config_.language_file != prev_lang) {
        ApplyLanguageByFile(config_.language_file);
    }
    if (config_.skin_name != prev_skin) {
        ApplySkinByName(config_.skin_name);
    }
    poll_timer_.setInterval(config_.monitoring_interval_ms);
    window_.ApplyConfig(config_);
    taskbar_window_.ApplyConfig(config_);
    taskbar_window_.SetLanguage(current_lang_);
    if (process_dialog_) {
        process_dialog_->UpdateConfig(config_);
    }
    RefreshTrayIcon();

    for (const auto& p : plugin_manager_.ListPlugins()) {
        plugin_manager_.SetPluginEnabled(p.id, !config_.IsPluginDisabled(p.id));
    }
    SyncTaskbarIntegration();
    RegisterHotkeys();
    if (!config_.hide_when_fullscreen && hidden_by_fullscreen_) {
        hidden_by_fullscreen_ = false;
        if (config_.show_floating_window) {
            window_.show();
        }
    }
    config_.SaveToFile(config_path_);
    RebuildMenu();
    OnTick();
}

void TrayController::RegisterHotkeys() {
    hotkey_manager_.UnregisterAll();
    if (!config_.hotkey_toggle_floating.empty()) {
        hotkey_manager_.RegisterAction(HotkeyAction::ToggleFloating,
                                       config_.hotkey_toggle_floating);
    }
    if (!config_.hotkey_toggle_taskbar.empty()) {
        hotkey_manager_.RegisterAction(HotkeyAction::ToggleTaskbar,
                                       config_.hotkey_toggle_taskbar);
    }
    if (!config_.hotkey_toggle_mouse_through.empty()) {
        hotkey_manager_.RegisterAction(HotkeyAction::ToggleMouseThrough,
                                       config_.hotkey_toggle_mouse_through);
    }
    if (!config_.hotkey_toggle_lock_position.empty()) {
        hotkey_manager_.RegisterAction(HotkeyAction::ToggleLockPosition,
                                       config_.hotkey_toggle_lock_position);
    }
    if (!config_.hotkey_open_options.empty()) {
        hotkey_manager_.RegisterAction(HotkeyAction::OpenOptions, config_.hotkey_open_options);
    }
    if (!config_.hotkey_open_history.empty()) {
        hotkey_manager_.RegisterAction(HotkeyAction::OpenHistory, config_.hotkey_open_history);
    }
}

void TrayController::OnHotkeyTriggered(HotkeyAction action) {
    switch (action) {
        case HotkeyAction::ToggleFloating:
            config_.show_floating_window = !window_.isVisible();
            hidden_by_fullscreen_ = false;
            window_.setVisible(config_.show_floating_window);
            if (config_.show_floating_window) {
                window_.raise();
            }
            config_.SaveToFile(config_path_);
            RebuildMenu();
            break;
        case HotkeyAction::ToggleTaskbar:
            config_.show_taskbar_window = !config_.show_taskbar_window;
            SyncTaskbarIntegration();
            config_.SaveToFile(config_path_);
            RebuildMenu();
            break;
        case HotkeyAction::ToggleMouseThrough:
            config_.mouse_through = !config_.mouse_through;
            window_.ApplyConfig(config_);
            config_.SaveToFile(config_path_);
            RebuildMenu();
            break;
        case HotkeyAction::ToggleLockPosition:
            config_.lock_position = !config_.lock_position;
            window_.ApplyConfig(config_);
            config_.SaveToFile(config_path_);
            RebuildMenu();
            break;
        case HotkeyAction::OpenOptions:
            ShowOptionsDialog(0);
            break;
        case HotkeyAction::OpenHistory:
            ShowHistoryDialog();
            break;
    }
}

void TrayController::OnTick() {
    const double dt_sec = std::max(0.1, static_cast<double>(elapsed_.restart()) / 1000.0);

    MonitorSnapshot snap;
    snap.net = net_monitor_.Sample(dt_sec, config_.interface_name);
    snap.process_net = process_net_monitor_.Sample(dt_sec);
    last_process_snap_ = snap.process_net;
    snap.sys = sys_monitor_.Sample(dt_sec);
    snap.hw = hwmon_monitor_.Sample();

    session_rx_bytes_ += snap.net.delta_rx_bytes;
    session_tx_bytes_ += snap.net.delta_tx_bytes;
    pending_rx_bytes_ += snap.net.delta_rx_bytes;
    pending_tx_bytes_ += snap.net.delta_tx_bytes;

    const QDate today = QDate::currentDate();
    if (pending_rx_bytes_ >= 1024 || pending_tx_bytes_ >= 1024) {
        const uint64_t up_kib = pending_tx_bytes_ / 1024;
        const uint64_t down_kib = pending_rx_bytes_ / 1024;
        pending_tx_bytes_ %= 1024;
        pending_rx_bytes_ %= 1024;
        history_store_.AddTraffic(today.year(), today.month(), today.day(), up_kib, down_kib);
    }
    for (const auto& app : snap.process_net.apps) {
        if (app.delta_tx_bytes > 0 || app.delta_rx_bytes > 0) {
            app_history_store_.AddAppTraffic(today.year(), today.month(), today.day(),
                                             app.app_name, app.delta_tx_bytes, app.delta_rx_bytes);
        }
    }

    const DailyTrafficRecord today_rec =
        history_store_.GetForDate(today.year(), today.month(), today.day());
    snap.today_total_kib = today_rec.TotalKib();

    const auto pitems = plugin_manager_.PollEnabledItems();
    snap.plugin_items.reserve(pitems.size());
    for (const auto& pi : pitems) {
        snap.plugin_items.push_back(
            PluginItemSnapshot{pi.plugin_id, pi.item_id, pi.label, pi.value});
    }

    window_.UpdateSnapshot(snap);
    taskbar_window_.UpdateSnapshot(snap);
    if (MacosMenubarHelper::IsSupported() && config_.show_taskbar_window) {
        UpdateMacosMenubar(snap);
    }
    if (process_dialog_ && process_dialog_->isVisible()) {
        process_dialog_->UpdateSnapshot(snap.process_net);
    }

    const QString up_str = FloatingWindow::FormatSpeed(
        snap.net.tx_bytes_per_sec, config_.unit_mode, config_.short_unit, false,
        config_.separate_value_unit_with_space);
    const QString dn_str = FloatingWindow::FormatSpeed(
        snap.net.rx_bytes_per_sec, config_.unit_mode, config_.short_unit, false,
        config_.separate_value_unit_with_space);
    QVariantMap dbus_metrics;
    dbus_metrics[QStringLiteral("interface")] = QString::fromStdString(snap.net.interface_name);
    dbus_metrics[QStringLiteral("up_text")] = up_str;
    dbus_metrics[QStringLiteral("down_text")] = dn_str;
    dbus_metrics[QStringLiteral("cpu_percent")] = snap.sys.cpu_usage_percent;
    dbus_metrics[QStringLiteral("mem_percent")] = snap.sys.memory.usage_percent;
    dbus_metrics[QStringLiteral("today_text")] =
        FloatingWindow::FormatTrafficKib(snap.today_total_kib);
    if (snap.process_net.has_active_app) {
        const QString app_dn = FloatingWindow::FormatSpeed(
            snap.process_net.top_app.rx_bytes_per_sec, config_.unit_mode, config_.short_unit,
            false, config_.separate_value_unit_with_space);
        const QString app_up = FloatingWindow::FormatSpeed(
            snap.process_net.top_app.tx_bytes_per_sec, config_.unit_mode, config_.short_unit,
            false, config_.separate_value_unit_with_space);
        dbus_metrics[QStringLiteral("top_app_name")] =
            QString::fromStdString(snap.process_net.top_app.app_name);
        dbus_metrics[QStringLiteral("top_app_rx_bps")] = snap.process_net.top_app.rx_bytes_per_sec;
        dbus_metrics[QStringLiteral("top_app_tx_bps")] = snap.process_net.top_app.tx_bytes_per_sec;
        dbus_metrics[QStringLiteral("top_app_text")] =
            QString("%1 (↓ %2 ↑ %3)")
                .arg(QString::fromStdString(snap.process_net.top_app.app_name), app_dn, app_up);
    } else {
        dbus_metrics[QStringLiteral("top_app_name")] = QString();
        dbus_metrics[QStringLiteral("top_app_rx_bps")] = 0.0;
        dbus_metrics[QStringLiteral("top_app_tx_bps")] = 0.0;
        dbus_metrics[QStringLiteral("top_app_text")] = QStringLiteral("Idle");
    }
    if (snap.hw.cpu_temp_c.has_value()) {
        dbus_metrics[QStringLiteral("cpu_temp_c")] = *snap.hw.cpu_temp_c;
    }
    if (snap.hw.gpu_temp_c.has_value()) {
        dbus_metrics[QStringLiteral("gpu_temp_c")] = *snap.hw.gpu_temp_c;
    }
    dbus_metrics[QStringLiteral("summary_text")] =
        QString("↑ %1  ↓ %2  CPU %3%  MEM %4%")
            .arg(up_str, dn_str, QString::number(snap.sys.cpu_usage_percent, 'f', 0),
                 QString::number(snap.sys.memory.usage_percent, 'f', 0));
    dbus_metrics[QStringLiteral("panel_markup")] =
        TaskbarWindow::BuildPanelMarkup(snap, config_, current_lang_);
    dbus_metrics[QStringLiteral("tooltip_text")] =
        FloatingWindow::BuildMonitorTooltip(snap, config_, current_lang_);
    dbus_service_.PublishMetrics(dbus_metrics);

    if (config_.hide_when_fullscreen && fullscreen_detector_.IsBackendAvailable()) {
        const bool other_fs = fullscreen_detector_.Poll();
        if (other_fs && window_.isVisible()) {
            hidden_by_fullscreen_ = true;
            window_.hide();
        } else if (!other_fs && hidden_by_fullscreen_) {
            hidden_by_fullscreen_ = false;
            if (config_.show_floating_window) {
                window_.show();
            }
        }
    }

    AlertMetrics am;
    am.today_total_kib = snap.today_total_kib;
    am.cpu_usage_percent = snap.sys.cpu_usage_percent;
    am.mem_usage_percent = snap.sys.memory.usage_percent;
    am.cpu_temp_c = snap.hw.cpu_temp_c;
    am.gpu_temp_c = snap.hw.gpu_temp_c;
    am.hdd_temp_c = snap.hw.hdd_temp_c;
    am.mainboard_temp_c = snap.hw.mainboard_temp_c;
    const auto alerts =
        alert_engine_.Evaluate(config_, am, QDateTime::currentSecsSinceEpoch());
    for (const auto& ev : alerts) {
        SendDesktopNotification(QString::fromStdString(ev.title),
                                QString::fromStdString(ev.body));
    }

    tray_icon_.setToolTip(FloatingWindow::BuildMonitorTooltip(snap, config_, current_lang_));

    if (++ticks_since_save_ >= 60) {
        ticks_since_save_ = 0;
        history_store_.SaveToFile(history_path_);
        app_history_store_.SaveToFile(app_history_path_);
    }
}

void TrayController::ShowContextMenu(const QPoint& global_pos) {
    RebuildMenu();
    menu_.popup(global_pos);
}

void TrayController::ShowOptionsDialog(int initial_tab) {
    std::vector<std::string> lang_files;
    lang_files.reserve(available_langs_.size());
    for (const auto& p : available_langs_) {
        lang_files.push_back(p.filename().string());
    }

    std::vector<PluginOptionEntry> plugin_entries;
    for (const auto& p : plugin_manager_.ListPlugins()) {
        plugin_entries.push_back(PluginOptionEntry{
            p.id, p.name, p.description, !config_.IsPluginDisabled(p.id), true});
    }

    const double original_opacity = config_.opacity;
    OptionsDialog dlg(config_, autostart_.IsEnabled(), net_monitor_.AvailableInterfaces(),
                      lang_files, plugin_entries, current_lang_, paths_.config_dir,
                      paths_.data_dir / "plugins", initial_tab, &window_);
    connect(&dlg, &OptionsDialog::opacityPreviewChanged, this,
            [this](double op) { window_.setWindowOpacity(op); });
    connect(&dlg, &OptionsDialog::pluginOptionsRequested, this,
            [this](const std::string& plugin_id) {
                plugin_manager_.ShowPluginOptions(plugin_id, &window_);
            });
    connect(&dlg, &OptionsDialog::checkUpdateRequested, this,
            [this]() { CheckForUpdates(true); });
    connect(&dlg, &OptionsDialog::applyRequested, this,
            [this](const AppConfig& applied_cfg, bool autostart_en) {
                const std::string exe_path = QCoreApplication::applicationFilePath().toStdString();
                autostart_.SetEnabled(autostart_en,
                                      exe_path.empty() ? "/usr/bin/trafficmonitor" : exe_path);
                ApplyConfig(applied_cfg);
            });

    if (dlg.exec() == QDialog::Accepted) {
        const std::string exe_path = QCoreApplication::applicationFilePath().toStdString();
        autostart_.SetEnabled(dlg.AutostartEnabled(),
                              exe_path.empty() ? "/usr/bin/trafficmonitor" : exe_path);
        ApplyConfig(dlg.ResultConfig());
    } else {
        window_.setWindowOpacity(original_opacity);
    }
}

void TrayController::ShowSkinDialog() {
    SkinDialog dlg(available_skins_, config_.skin_name, paths_.data_dir / "skins", current_lang_,
                   &window_);
    if (dlg.exec() == QDialog::Accepted) {
        const std::string chosen = dlg.SelectedSkinName();
        if (!chosen.empty()) {
            ApplySkinByName(chosen);
        }
    }
}

void TrayController::ShowIconSelectDialog() {
    IconSelectDialog dlg(config_.notify_icon_style, current_lang_, &window_);
    if (dlg.exec() == QDialog::Accepted) {
        config_.notify_icon_style = dlg.SelectedStyle();
        RefreshTrayIcon();
        config_.SaveToFile(config_path_);
    }
}

void TrayController::RebuildMenu() {
    menu_.clear();

    auto tr = [this](const char* key, const char* fallback) -> QString {
        return QString::fromStdString(current_lang_.Get(key, fallback));
    };

    // 1. Select Network Connections (exact Windows IDR_MENU1 top item)
    auto* iface_menu = menu_.addMenu(tr("TXT_SELECT_CONNECTIONS", "&Select Network Connections"));
    auto* iface_group = new QActionGroup(iface_menu);
    iface_group->setExclusive(true);

    auto* auto_iface = iface_menu->addAction(tr("TXT_AUTO_SELECT", "&Auto Select"));
    auto_iface->setCheckable(true);
    auto_iface->setChecked(config_.interface_name.empty() || config_.interface_name == "auto");
    iface_group->addAction(auto_iface);
    connect(auto_iface, &QAction::triggered, this, [this]() { SelectInterface(""); });

    for (const auto& iface : net_monitor_.AvailableInterfaces()) {
        auto* act = iface_menu->addAction(QString::fromStdString(iface));
        act->setCheckable(true);
        act->setChecked(config_.interface_name == iface);
        iface_group->addAction(act);
        connect(act, &QAction::triggered, this, [this, iface]() { SelectInterface(iface); });
    }
    iface_menu->addSeparator();
    auto* refresh_ifaces =
        iface_menu->addAction(tr("IDS_REFRESH_CONNECTION_LIST", "Refresh connection list"));
    connect(refresh_ifaces, &QAction::triggered, this, [this]() {
        OnTick();
        RebuildMenu();
    });

    // 2. Connection Details & App Network Usage
    auto* details_action = menu_.addAction(tr("TXT_CONNECTION_DETAILS", "Connection &Details"));
    connect(details_action, &QAction::triggered, this,
            &TrayController::ShowConnectionDetailsDialog);

    auto* app_usage_action = menu_.addAction(QStringLiteral("App &Network Usage..."));
    connect(app_usage_action, &QAction::triggered, this,
            &TrayController::ShowProcessTrafficDialog);

    menu_.addSeparator();

    // 3. Window toggles matching Windows IDR_MENU1 order
    auto* ontop_action = menu_.addAction(tr("TXT_ALWAYS_ON_TOP", "Always on &Top"));
    ontop_action->setCheckable(true);
    ontop_action->setChecked(config_.always_on_top);
    connect(ontop_action, &QAction::toggled, this, [this](bool checked) {
        config_.always_on_top = checked;
        window_.ApplyConfig(config_);
        config_.SaveToFile(config_path_);
    });

    auto* mthrough_action = menu_.addAction(tr("TXT_MOUSE_PENETRATE", "Mo&use Penetrate"));
    mthrough_action->setCheckable(true);
    mthrough_action->setChecked(config_.mouse_through);
    connect(mthrough_action, &QAction::toggled, this, [this](bool checked) {
        config_.mouse_through = checked;
        window_.ApplyConfig(config_);
        config_.SaveToFile(config_path_);
    });

    auto* lock_action = menu_.addAction(tr("TXT_LOCK_WINDOW_POS", "&Lock Window Position"));
    lock_action->setCheckable(true);
    lock_action->setChecked(config_.lock_position);
    connect(lock_action, &QAction::toggled, this, [this](bool checked) {
        config_.lock_position = checked;
        window_.ApplyConfig(config_);
        config_.SaveToFile(config_path_);
    });

    auto* more_info_action = menu_.addAction(tr("TXT_SHOW_MORE_INFO", "Show More &Info"));
    more_info_action->setCheckable(true);
    more_info_action->setChecked(window_.ShowMoreInfo());
    connect(more_info_action, &QAction::toggled, this, [this](bool checked) {
        config_.show_more_info = checked;
        window_.SetShowMoreInfo(checked);
        config_.SaveToFile(config_path_);
    });

    auto* show_taskbar_action =
        menu_.addAction(tr("TXT_SHOW_TASKBAR_WINDOW", "Show Taskbar &Window"));
    show_taskbar_action->setCheckable(true);
    show_taskbar_action->setChecked(config_.show_taskbar_window);
    connect(show_taskbar_action, &QAction::toggled, this, [this](bool visible) {
        config_.show_taskbar_window = visible;
        SyncTaskbarIntegration();
        config_.SaveToFile(config_path_);
    });

    auto* show_win_action = menu_.addAction(tr("TXT_SHOW_MAIN_WINDOW", "Show &Main Window"));
    show_win_action->setCheckable(true);
    show_win_action->setChecked(window_.isVisible());
    connect(show_win_action, &QAction::toggled, this, [this](bool visible) {
        config_.show_floating_window = visible;
        window_.setVisible(visible);
        config_.SaveToFile(config_path_);
    });

    // 4. Window Opacity submenu (exact Windows 100/80/60/40/20%)
    auto* opacity_menu = menu_.addMenu(tr("TXT_WINDOW_OPACITY", "Window O&pacity"));
    auto* opacity_group = new QActionGroup(opacity_menu);
    opacity_group->setExclusive(true);
    const int current_pct = static_cast<int>(std::round(config_.opacity * 100.0));
    for (int pct : {100, 80, 60, 40, 20}) {
        auto* act = opacity_menu->addAction(QString::number(pct) + "%");
        act->setCheckable(true);
        act->setChecked(std::abs(current_pct - pct) <= 5);
        opacity_group->addAction(act);
        connect(act, &QAction::triggered, this, [this, pct]() {
            config_.opacity = static_cast<double>(pct) / 100.0;
            window_.ApplyConfig(config_);
            config_.SaveToFile(config_path_);
        });
    }

    menu_.addSeparator();

    // 5. Other Functions submenu (exact Windows IDR_MENU1)
    auto* other_menu = menu_.addMenu(tr("TXT_OTHER_FUNCTIONS", "Other &Functions"));

    auto* skin_dlg_act = other_menu->addAction(tr("TXT_CHANGE_SKIN", "Change &Skin..."));
    connect(skin_dlg_act, &QAction::triggered, this, &TrayController::ShowSkinDialog);

    auto* icon_dlg_act =
        other_menu->addAction(tr("TXT_CHANGE_NOTIFY_ICON", "Change &Notify Icon..."));
    connect(icon_dlg_act, &QAction::triggered, this, &TrayController::ShowIconSelectDialog);

    auto* out_border_act = other_menu->addAction(
        tr("TXT_ALLOW_OUT_OF_BOUNDARIES", "Allow Out of Screen &Boundaries"));
    out_border_act->setCheckable(true);
    out_border_act->setChecked(config_.allow_out_of_border);
    connect(out_border_act, &QAction::toggled, this, [this](bool checked) {
        config_.allow_out_of_border = checked;
        window_.ApplyConfig(config_);
        config_.SaveToFile(config_path_);
    });

    auto* history_action = other_menu->addAction(
        tr("TXT_HISTORY_TRAFFIC_STATISTICS", "&Historical Traffic Statistics"));
    connect(history_action, &QAction::triggered, this, [this]() { ShowHistoryDialog(0); });

    auto* plugin_mgr_action = other_menu->addAction(tr("TXT_PLUGIN_MANAGE", "Plug-in Manage..."));
    connect(plugin_mgr_action, &QAction::triggered, this, [this]() { ShowOptionsDialog(4); });

    auto* task_mgr_action = other_menu->addAction(tr("TXT_TASK_MANAGER", "&Task Manager"));
    connect(task_mgr_action, &QAction::triggered, this, &TrayController::OpenTaskManager);

    // 6. Options
    auto* options_action = menu_.addAction(tr("TXT_OPTIONS", "&Options..."));
    connect(options_action, &QAction::triggered, this, [this]() { ShowOptionsDialog(0); });

    // 7. Help submenu (exact Windows IDR_MENU1)
    auto* help_menu = menu_.addMenu(tr("TXT_HELP_MENU", "&Help"));
    auto* help_doc_act = help_menu->addAction(tr("TXT_HELP", "&Help"));
    connect(help_doc_act, &QAction::triggered, this, []() {
        const std::string url = "https://github.com/zhongyang219/TrafficMonitor/wiki";
        if (IsSafeExternalUrl(url)) {
            QDesktopServices::openUrl(QUrl(QString::fromStdString(url)));
        }
    });
    auto* faq_act = help_menu->addAction(tr("TXT_FAQ", "&Frequently Asked Questions"));
    connect(faq_act, &QAction::triggered, this, []() {
        const std::string url =
            "https://github.com/zhongyang219/TrafficMonitor/blob/master/Help_en-us.md";
        if (IsSafeExternalUrl(url)) {
            QDesktopServices::openUrl(QUrl(QString::fromStdString(url)));
        }
    });
    auto* changelog_act = help_menu->addAction(tr("TXT_UPDATE_LOG", "Update &Log"));
    connect(changelog_act, &QAction::triggered, this, []() {
        const std::string url = "https://github.com/zhongyang219/TrafficMonitor/releases";
        if (IsSafeExternalUrl(url)) {
            QDesktopServices::openUrl(QUrl(QString::fromStdString(url)));
        }
    });
    help_menu->addSeparator();
    auto* update_action = help_menu->addAction(tr("TXT_CHECK_UPDATE", "&Check for Update..."));
    connect(update_action, &QAction::triggered, this, [this]() { CheckForUpdates(true); });
    auto* about_action = help_menu->addAction(tr("TXT_ABOUT", "&About..."));
    connect(about_action, &QAction::triggered, this, &TrayController::ShowAboutDialog);

    menu_.addSeparator();

    // 8. Exit
    auto* quit_action = menu_.addAction(tr("TXT_EXIT", "E&xit"));
    connect(quit_action, &QAction::triggered, this, [this]() {
        SaveState();
        QCoreApplication::quit();
    });
}

void TrayController::ApplySkinByName(const std::string& skin_name) {
    std::filesystem::path chosen;
    for (const auto& dir : available_skins_) {
        if (dir.filename().string() == skin_name) {
            chosen = dir;
            break;
        }
    }
    if (chosen.empty() && !available_skins_.empty()) {
        chosen = available_skins_.front();
    }

    SkinData loaded;
    if (!chosen.empty() && LoadSkinFromDirectory(chosen, loaded)) {
        current_skin_ = loaded;
        config_.skin_name = chosen.filename().string();
        config_.SaveToFile(config_path_);
    } else {
        current_skin_ = SkinData{};
        current_skin_.layout_l.width = 232;
        current_skin_.layout_l.height = 55;
        current_skin_.layout_l.items[DisplayItem::Up] = {12, 8, 108, TextAlignment::Left, true};
        current_skin_.layout_l.items[DisplayItem::Down] = {120, 8, 110, TextAlignment::Left, true};
        current_skin_.layout_l.items[DisplayItem::Cpu] = {12, 28, 108, TextAlignment::Left, true};
        current_skin_.layout_l.items[DisplayItem::Memory] = {120, 28, 110, TextAlignment::Left,
                                                             true};
        current_skin_.layout_s.width = 232;
        current_skin_.layout_s.height = 36;
        current_skin_.layout_s.items[DisplayItem::Up] = {12, 8, 108, TextAlignment::Left, true};
        current_skin_.layout_s.items[DisplayItem::Down] = {120, 8, 110, TextAlignment::Left, true};
    }

    window_.SetSkin(current_skin_);
}

void TrayController::ApplyLanguageByFile(const std::string& lang_filename) {
    if (lang_filename.empty() || lang_filename == "auto") {
        const std::string sys_bcp = LowerAscii(QLocale::system().bcp47Name().toStdString());
        const std::string sys_prefix = sys_bcp.substr(0, sys_bcp.find('-'));
        std::filesystem::path best_match;
        std::filesystem::path english_fallback;
        for (const auto& file : available_langs_) {
            if (file.filename().string() == "English.ini") {
                english_fallback = file;
            }
            LanguagePack probe;
            if (probe.LoadFromFile(file)) {
                const std::string pack_bcp = LowerAscii(probe.Meta().bcp_47);
                if (pack_bcp == sys_bcp) {
                    best_match = file;
                    break;
                }
                if (best_match.empty() && !sys_prefix.empty() &&
                    pack_bcp.rfind(sys_prefix, 0) == 0) {
                    best_match = file;
                }
            }
        }
        const auto target = !best_match.empty() ? best_match : english_fallback;
        if (!target.empty()) {
            LanguagePack pack;
            if (pack.LoadFromFile(target)) {
                current_lang_ = pack;
                window_.SetLanguage(current_lang_);
                taskbar_window_.SetLanguage(current_lang_);
                return;
            }
        }
        return;
    }

    for (const auto& file : available_langs_) {
        if (file.filename().string() == lang_filename) {
            LanguagePack pack;
            if (pack.LoadFromFile(file)) {
                current_lang_ = pack;
                config_.language_file = lang_filename;
                config_.SaveToFile(config_path_);
                window_.SetLanguage(current_lang_);
                taskbar_window_.SetLanguage(current_lang_);
                return;
            }
        }
    }
}

void TrayController::SelectInterface(const std::string& iface) {
    config_.interface_name = iface;
    config_.SaveToFile(config_path_);
    OnTick();
}

void TrayController::SendDesktopNotification(const QString& title, const QString& body) {
#ifndef __APPLE__
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        QDBusInterface iface(QStringLiteral("org.freedesktop.Notifications"),
                             QStringLiteral("/org/freedesktop/Notifications"),
                             QStringLiteral("org.freedesktop.Notifications"), bus);
        if (iface.isValid()) {
            QDBusReply<uint> reply = iface.call(
                QStringLiteral("Notify"), QStringLiteral("TrafficMonitor"), static_cast<uint>(0),
                QStringLiteral("trafficmonitor"), title, body, QStringList(), QVariantMap(), 5000);
            if (reply.isValid()) {
                return;
            }
        }
    }
#endif
    if (tray_icon_.isVisible()) {
        tray_icon_.showMessage(title, body, QSystemTrayIcon::Warning, 5000);
    }
}

void TrayController::ShowConnectionDetailsDialog() {
    ConnectionDetailsDialog dlg(config_.interface_name, current_lang_, start_epoch_sec_,
                                session_rx_bytes_, session_tx_bytes_, &window_);
    dlg.exec();
}

void TrayController::ShowProcessTrafficDialog() {
    if (!process_dialog_) {
        process_dialog_ = new ProcessTrafficDialog(
            config_, current_lang_, process_net_monitor_.IncludeLoopback(), &app_history_store_,
            nullptr);
        process_dialog_->setAttribute(Qt::WA_DeleteOnClose);
        connect(process_dialog_, &ProcessTrafficDialog::resetTotalsRequested, this, [this]() {
            process_net_monitor_.ResetTotals();
            last_process_snap_ = process_net_monitor_.Sample(1.0);
            if (process_dialog_) {
                process_dialog_->UpdateSnapshot(last_process_snap_);
            }
        });
        connect(process_dialog_, &ProcessTrafficDialog::includeLoopbackChanged, this,
                [this](bool include) {
                    process_net_monitor_.SetIncludeLoopback(include);
                    last_process_snap_ = process_net_monitor_.Sample(1.0);
                    if (process_dialog_) {
                        process_dialog_->UpdateSnapshot(last_process_snap_);
                    }
                });
        connect(process_dialog_, &ProcessTrafficDialog::openDailyHistoryRequested, this,
                [this]() { ShowHistoryDialog(2); });
    }
    process_dialog_->UpdateConfig(config_);
    process_dialog_->UpdateSnapshot(last_process_snap_);
    process_dialog_->show();
    process_dialog_->raise();
    process_dialog_->activateWindow();
}

void TrayController::CheckForUpdates(bool user_initiated) {
    update_check_user_initiated_ = user_initiated;
    update_checker_.CheckForUpdates();
}

void TrayController::ShowHistoryDialog(int initial_tab) {
    HistoryDialog dlg(history_store_, app_history_store_, current_lang_, initial_tab, &window_);
    connect(&dlg, &HistoryDialog::historyCleared, this, [this]() {
        history_store_.SaveToFile(history_path_);
        app_history_store_.SaveToFile(app_history_path_);
    });
    connect(&dlg, &HistoryDialog::openLiveAppMonitorRequested, this,
            &TrayController::ShowProcessTrafficDialog);
    dlg.exec();
}

void TrayController::ShowAboutDialog() {
    QDialog dlg(&window_);
    dlg.setWindowTitle(
        QString::fromStdString(current_lang_.GetClean("TXT_TITLE_ABOUT", "About TrafficMonitor")));

    auto* layout = new QVBoxLayout(&dlg);
#ifdef __APPLE__
    QString body = QStringLiteral(
        "<b>TrafficMonitor V1.86.0 (macOS Native Qt 6)</b><br/>"
        "Copyright (C) ZhongYang &amp; Contributors<br/><br/>"
        "Full Windows feature-parity network speed, CPU, memory &amp; hardware monitor.<br/>"
        "Unprivileged native telemetry via macOS system APIs.");
#else
    QString body = QStringLiteral(
        "<b>TrafficMonitor V1.86.0 (Linux Native Qt 6)</b><br/>"
        "Copyright (C) ZhongYang &amp; Contributors<br/><br/>"
        "Full Windows feature-parity network speed, CPU, memory &amp; hardware monitor.<br/>"
        "Unprivileged telemetry via /proc and /sys/class/hwmon.");
#endif
    if (!current_lang_.Meta().translator.empty()) {
        body += QString("<br/><br/>%1 Translator: %2")
                    .arg(QString::fromStdString(current_lang_.Meta().display_name),
                         QString::fromStdString(current_lang_.Meta().translator));
    }

    auto* label = new QLabel(body, &dlg);
    label->setWordWrap(true);
    layout->addWidget(label);

    const std::string project_url = "https://github.com/zhongyang219/TrafficMonitor";
    auto* link_btn = new QPushButton(
        QString::fromStdString(current_lang_.GetClean("IDS_GOTO_GITHUB", "Open GitHub Repository")),
        &dlg);
    connect(link_btn, &QPushButton::clicked, &dlg, [project_url]() {
        if (IsSafeExternalUrl(project_url)) {
            QDesktopServices::openUrl(QUrl(QString::fromStdString(project_url)));
        }
    });
    layout->addWidget(link_btn);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    layout->addWidget(buttons);

    dlg.exec();
}

}  // namespace tm_linux
