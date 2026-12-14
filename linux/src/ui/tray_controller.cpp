#include "ui/tray_controller.h"

#include "core/url_guard.h"
#include "ui/connection_details_dialog.h"
#include "ui/history_dialog.h"
#include "ui/options_dialog.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDate>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace tm_linux {

TrayController::TrayController(const AppPaths& paths,
                               std::filesystem::path fallback_assets_root,
                               QObject* parent)
    : QObject(parent),
      paths_(paths),
      fallback_assets_root_(std::move(fallback_assets_root)),
      autostart_(paths.autostart_dir),
      config_path_(paths.config_dir / "settings.ini"),
      update_checker_("1.86.0"),
      history_path_(paths.data_dir / "history_traffic.dat") {
    EnsureUserDirectories(paths_);

    config_.LoadFromFile(config_path_);
    config_.Clamp();
    history_store_.LoadFromFile(history_path_);

    std::vector<std::filesystem::path> plugin_dirs = {
        paths_.data_dir / "plugins",
        "/usr/lib/x86_64-linux-gnu/trafficmonitor/plugins",
        "/usr/lib/aarch64-linux-gnu/trafficmonitor/plugins",
        "/usr/lib/trafficmonitor/plugins",
    };
    const std::filesystem::path exe_dir =
        std::filesystem::path(QCoreApplication::applicationDirPath().toStdString());
    if (!exe_dir.empty()) {
        plugin_dirs.push_back(exe_dir / "plugins");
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
    for (const auto& p : plugin_manager_.ListPlugins()) {
        plugin_manager_.SetPluginEnabled(p.id, !config_.IsPluginDisabled(p.id));
    }

    if (config_.has_window_pos) {
        window_.move(config_.window_x, config_.window_y);
    }

    connect(&window_, &FloatingWindow::contextMenuRequested, this,
            &TrayController::ShowContextMenu);
    connect(&taskbar_window_, &TaskbarWindow::contextMenuRequested, this,
            &TrayController::ShowContextMenu);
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

    const QIcon app_icon = BuildAppIcon();
    QApplication::setWindowIcon(app_icon);
    tray_icon_.setIcon(app_icon);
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

    connect(&update_checker_, &UpdateChecker::checkFinished, this,
            [this](bool success, const UpdateReleaseInfo& info, const QString& err) {
                const bool interactive = update_check_user_initiated_;
                update_check_user_initiated_ = false;
                if (!success) {
                    if (interactive) {
                        QMessageBox::warning(&window_, QStringLiteral("Update Check Failed"), err);
                    }
                    return;
                }
                if (info.update_available) {
                    const QString msg =
                        QString("A newer version (%1) is available.\nOpen the release page?")
                            .arg(QString::fromStdString(info.tag_name));
                    if (QMessageBox::question(&window_, QStringLiteral("Update Available"), msg,
                                              QMessageBox::Yes | QMessageBox::No) ==
                        QMessageBox::Yes) {
                        if (IsSafeExternalUrl(info.html_url)) {
                            QDesktopServices::openUrl(QUrl(QString::fromStdString(info.html_url)));
                        }
                    }
                } else if (interactive) {
                    QMessageBox::information(
                        &window_, QStringLiteral("Up to Date"),
                        QString("TrafficMonitor is up to date (latest: %1).")
                            .arg(QString::fromStdString(info.tag_name)));
                }
            });

    poll_timer_.setInterval(1000);
    connect(&poll_timer_, &QTimer::timeout, this, &TrayController::OnTick);
}

TrayController::~TrayController() {
    SaveState();
}

void TrayController::Start() {
    elapsed_.start();
    OnTick();
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        tray_icon_.show();
    }
    if (config_.show_floating_window) {
        window_.show();
        fullscreen_detector_.AddIgnoredWindow(static_cast<uint64_t>(window_.winId()));
    }
    if (config_.show_taskbar_window) {
        taskbar_window_.show();
        fullscreen_detector_.AddIgnoredWindow(static_cast<uint64_t>(taskbar_window_.winId()));
    }
    dbus_service_.RegisterOnSessionBus();
    if (config_.check_updates_on_startup) {
        CheckForUpdates(false);
    }
    poll_timer_.start();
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
    config_.SaveToFile(config_path_);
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
    window_.ApplyConfig(config_);
    taskbar_window_.ApplyConfig(config_);
    for (const auto& p : plugin_manager_.ListPlugins()) {
        plugin_manager_.SetPluginEnabled(p.id, !config_.IsPluginDisabled(p.id));
    }
    taskbar_window_.setVisible(config_.show_taskbar_window);
    if (config_.show_taskbar_window) {
        fullscreen_detector_.AddIgnoredWindow(static_cast<uint64_t>(taskbar_window_.winId()));
    }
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
            config_.show_taskbar_window = !taskbar_window_.isVisible();
            taskbar_window_.setVisible(config_.show_taskbar_window);
            if (config_.show_taskbar_window) {
                fullscreen_detector_.AddIgnoredWindow(
                    static_cast<uint64_t>(taskbar_window_.winId()));
            }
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
            ShowOptionsDialog();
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
    snap.sys = sys_monitor_.Sample(dt_sec);
    snap.hw = hwmon_monitor_.Sample();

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

    const QString up_str = FloatingWindow::FormatSpeed(snap.net.tx_bytes_per_sec,
                                                       config_.unit_mode, config_.short_unit);
    const QString dn_str = FloatingWindow::FormatSpeed(snap.net.rx_bytes_per_sec,
                                                       config_.unit_mode, config_.short_unit);
    QVariantMap dbus_metrics;
    dbus_metrics[QStringLiteral("interface")] = QString::fromStdString(snap.net.interface_name);
    dbus_metrics[QStringLiteral("up_text")] = up_str;
    dbus_metrics[QStringLiteral("down_text")] = dn_str;
    dbus_metrics[QStringLiteral("cpu_percent")] = snap.sys.cpu_usage_percent;
    dbus_metrics[QStringLiteral("mem_percent")] = snap.sys.memory.usage_percent;
    dbus_metrics[QStringLiteral("today_text")] =
        FloatingWindow::FormatTrafficKib(snap.today_total_kib);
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
    dbus_service_.PublishMetrics(dbus_metrics);

    // Fullscreen auto-hide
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

    // Threshold alerts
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

    const QString tip =
        QString("TrafficMonitor (%1)\nUP: %2  DN: %3\nCPU: %4%  MEM: %5%")
            .arg(QString::fromStdString(snap.net.interface_name))
            .arg(FloatingWindow::FormatSpeed(snap.net.tx_bytes_per_sec, config_.unit_mode,
                                             config_.short_unit))
            .arg(FloatingWindow::FormatSpeed(snap.net.rx_bytes_per_sec, config_.unit_mode,
                                             config_.short_unit))
            .arg(QString::number(snap.sys.cpu_usage_percent, 'f', 0))
            .arg(QString::number(snap.sys.memory.usage_percent, 'f', 0));
    tray_icon_.setToolTip(tip);

    if (++ticks_since_save_ >= 60) {
        ticks_since_save_ = 0;
        history_store_.SaveToFile(history_path_);
    }
}

void TrayController::ShowContextMenu(const QPoint& global_pos) {
    RebuildMenu();
    menu_.popup(global_pos);
}

void TrayController::ShowOptionsDialog() {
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
                      lang_files, plugin_entries, &window_);
    connect(&dlg, &OptionsDialog::opacityPreviewChanged, this,
            [this](double op) { window_.setWindowOpacity(op); });
    connect(&dlg, &OptionsDialog::pluginOptionsRequested, this,
            [this](const std::string& plugin_id) {
                plugin_manager_.ShowPluginOptions(plugin_id, &window_);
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

void TrayController::RebuildMenu() {
    menu_.clear();

    // Show/hide floating window
    auto* show_win_action = menu_.addAction(QStringLiteral("Show Floating Window"));
    show_win_action->setCheckable(true);
    show_win_action->setChecked(window_.isVisible());
    connect(show_win_action, &QAction::toggled, this, [this](bool visible) {
        config_.show_floating_window = visible;
        window_.setVisible(visible);
        config_.SaveToFile(config_path_);
    });

    // Show/hide taskbar bar
    auto* show_taskbar_action = menu_.addAction(QStringLiteral("Show Taskbar / Panel Bar"));
    show_taskbar_action->setCheckable(true);
    show_taskbar_action->setChecked(taskbar_window_.isVisible());
    connect(show_taskbar_action, &QAction::toggled, this, [this](bool visible) {
        config_.show_taskbar_window = visible;
        taskbar_window_.setVisible(visible);
        if (visible) {
            fullscreen_detector_.AddIgnoredWindow(static_cast<uint64_t>(taskbar_window_.winId()));
        }
        config_.SaveToFile(config_path_);
    });

    // Show more info toggle
    auto* more_info_action = menu_.addAction(
        QString::fromStdString(current_lang_.Get("IDS_SHOW_HIDE_MORE_INFO", "Show More Info")));
    more_info_action->setCheckable(true);
    more_info_action->setChecked(window_.ShowMoreInfo());
    connect(more_info_action, &QAction::toggled, this, [this](bool checked) {
        config_.show_more_info = checked;
        window_.SetShowMoreInfo(checked);
        config_.SaveToFile(config_path_);
    });

    // Quick behavior toggles
    auto* lock_action = menu_.addAction(QStringLiteral("Lock Window Position"));
    lock_action->setCheckable(true);
    lock_action->setChecked(config_.lock_position);
    connect(lock_action, &QAction::toggled, this, [this](bool checked) {
        config_.lock_position = checked;
        window_.ApplyConfig(config_);
        config_.SaveToFile(config_path_);
    });

    auto* mthrough_action = menu_.addAction(QStringLiteral("Mouse-Through"));
    mthrough_action->setCheckable(true);
    mthrough_action->setChecked(config_.mouse_through);
    connect(mthrough_action, &QAction::toggled, this, [this](bool checked) {
        config_.mouse_through = checked;
        window_.ApplyConfig(config_);
        config_.SaveToFile(config_path_);
    });

    auto* ontop_action = menu_.addAction(QStringLiteral("Always on Top"));
    ontop_action->setCheckable(true);
    ontop_action->setChecked(config_.always_on_top);
    connect(ontop_action, &QAction::toggled, this, [this](bool checked) {
        config_.always_on_top = checked;
        window_.ApplyConfig(config_);
        config_.SaveToFile(config_path_);
    });

    menu_.addSeparator();

    // Network interface selector
    auto* iface_menu = menu_.addMenu(QStringLiteral("Network Interface"));
    auto* iface_group = new QActionGroup(iface_menu);
    iface_group->setExclusive(true);

    auto* auto_iface = iface_menu->addAction(QStringLiteral("Auto (All)"));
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

    // Skin selector
    auto* skin_menu = menu_.addMenu(
        QString::fromStdString(current_lang_.Get("IDS_CHANGE_SKIN", "Change Skin")));
    auto* skin_group = new QActionGroup(skin_menu);
    skin_group->setExclusive(true);
    for (const auto& skin_path : available_skins_) {
        const std::string name = skin_path.filename().string();
        auto* act = skin_menu->addAction(QString::fromStdString(name));
        act->setCheckable(true);
        act->setChecked(name == config_.skin_name);
        skin_group->addAction(act);
        connect(act, &QAction::triggered, this, [this, name]() { ApplySkinByName(name); });
    }

    // Language selector
    if (!available_langs_.empty()) {
        auto* lang_menu = menu_.addMenu(QStringLiteral("Language"));
        auto* lang_group = new QActionGroup(lang_menu);
        lang_group->setExclusive(true);
        for (const auto& lang_path : available_langs_) {
            const std::string fname = lang_path.filename().string();
            auto* act = lang_menu->addAction(QString::fromStdString(lang_path.stem().string()));
            act->setCheckable(true);
            act->setChecked(fname == config_.language_file);
            lang_group->addAction(act);
            connect(act, &QAction::triggered, this,
                    [this, fname]() { ApplyLanguageByFile(fname); });
        }
    }

    menu_.addSeparator();

    // Options dialog
    auto* options_action = menu_.addAction(QStringLiteral("Options..."));
    connect(options_action, &QAction::triggered, this, &TrayController::ShowOptionsDialog);

    // Connection details
    auto* details_action = menu_.addAction(QStringLiteral("Connection Details..."));
    connect(details_action, &QAction::triggered, this,
            &TrayController::ShowConnectionDetailsDialog);

    // History dialog
    auto* history_action = menu_.addAction(QString::fromStdString(
        current_lang_.Get("IDS_OPEN_HISTORICAL_TRAFFIC", "Historical Traffic...")));
    connect(history_action, &QAction::triggered, this, &TrayController::ShowHistoryDialog);

    // Check for updates
    auto* update_action = menu_.addAction(QStringLiteral("Check for Updates..."));
    connect(update_action, &QAction::triggered, this, [this]() { CheckForUpdates(true); });

    // Autostart toggle
    auto* autostart_action = menu_.addAction(QStringLiteral("Start on Login"));
    autostart_action->setCheckable(true);
    autostart_action->setChecked(autostart_.IsEnabled());
    connect(autostart_action, &QAction::toggled, this, [this](bool enabled) {
        const std::string exe_path = QCoreApplication::applicationFilePath().toStdString();
        autostart_.SetEnabled(enabled, exe_path.empty() ? "/usr/bin/trafficmonitor" : exe_path);
    });

    // About dialog
    auto* about_action = menu_.addAction(QStringLiteral("About TrafficMonitor"));
    connect(about_action, &QAction::triggered, this, &TrayController::ShowAboutDialog);

    menu_.addSeparator();

    auto* quit_action = menu_.addAction(QStringLiteral("Quit"));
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
    for (const auto& file : available_langs_) {
        if (file.filename().string() == lang_filename) {
            LanguagePack pack;
            if (pack.LoadFromFile(file)) {
                current_lang_ = pack;
                config_.language_file = lang_filename;
                config_.SaveToFile(config_path_);
                window_.SetLanguage(current_lang_);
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
    if (tray_icon_.isVisible()) {
        tray_icon_.showMessage(title, body, QSystemTrayIcon::Warning, 5000);
    }
}

void TrayController::ShowConnectionDetailsDialog() {
    ConnectionDetailsDialog dlg(config_.interface_name, &window_);
    dlg.exec();
}

void TrayController::CheckForUpdates(bool user_initiated) {
    update_check_user_initiated_ = user_initiated;
    update_checker_.CheckForUpdates();
}

void TrayController::ShowHistoryDialog() {
    HistoryDialog dlg(history_store_, &window_);
    connect(&dlg, &HistoryDialog::historyCleared, this,
            [this]() { history_store_.SaveToFile(history_path_); });
    dlg.exec();
}

void TrayController::ShowAboutDialog() {
    QDialog dlg(&window_);
    dlg.setWindowTitle(QStringLiteral("About TrafficMonitor"));

    auto* layout = new QVBoxLayout(&dlg);
    auto* label = new QLabel(
        QStringLiteral("<b>TrafficMonitor for Linux</b><br/>"
                       "Native Qt 6 network speed &amp; hardware monitor.<br/>"
                       "Unprivileged telemetry via /proc and /sys/class/hwmon."),
        &dlg);
    label->setWordWrap(true);
    layout->addWidget(label);

    const std::string project_url = "https://github.com/zhongyang219/TrafficMonitor";
    auto* link_btn = new QPushButton(QStringLiteral("Open Project Website"), &dlg);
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

QIcon TrayController::BuildAppIcon() const {
    QIcon themed = QIcon::fromTheme(QStringLiteral("trafficmonitor"));
    if (!themed.isNull()) {
        return themed;
    }

    QPixmap pix(64, 64);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(QColor(30, 136, 229));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(4, 4, 56, 56, 12, 12);

    p.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    // Up arrow
    p.drawLine(22, 44, 22, 20);
    p.drawLine(14, 28, 22, 20);
    p.drawLine(30, 28, 22, 20);
    // Down arrow
    p.drawLine(42, 20, 42, 44);
    p.drawLine(34, 36, 42, 44);
    p.drawLine(50, 36, 42, 44);
    return QIcon(pix);
}

}  // namespace tm_linux
