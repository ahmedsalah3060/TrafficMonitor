#include "ui/tray_controller.h"

#include "core/url_guard.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QTableWidget>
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
      history_path_(paths.data_dir / "history_traffic.dat") {
    EnsureUserDirectories(paths_);

    const QString settings_file =
        QString::fromStdString((paths_.config_dir / "settings.ini").string());
    settings_ = std::make_unique<QSettings>(settings_file, QSettings::IniFormat);

    history_store_.LoadFromFile(history_path_);

    const auto skin_dirs = SkinSearchDirs(
        paths_, fallback_assets_root_.empty() ? std::filesystem::path{}
                                              : (fallback_assets_root_ / "skins"));
    available_skins_ = DiscoverSkins(skin_dirs);

    const auto lang_dirs = LanguageSearchDirs(
        paths_, fallback_assets_root_.empty() ? std::filesystem::path{}
                                              : (fallback_assets_root_ / "language"));
    available_langs_ = DiscoverLanguages(lang_dirs);

    selected_interface_ = settings_->value("network/interface", "").toString().toStdString();
    active_skin_name_ = settings_->value("ui/skin", "0默认皮肤").toString().toStdString();
    active_lang_file_ = settings_->value("ui/language", "English.ini").toString().toStdString();
    const bool show_more = settings_->value("ui/show_more_info", true).toBool();

    ApplyLanguageByFile(active_lang_file_);
    ApplySkinByName(active_skin_name_);
    window_.SetShowMoreInfo(show_more);

    if (settings_->contains("ui/window_x") && settings_->contains("ui/window_y")) {
        window_.move(settings_->value("ui/window_x").toInt(),
                     settings_->value("ui/window_y").toInt());
    }

    connect(&window_, &FloatingWindow::contextMenuRequested, this,
            &TrayController::ShowContextMenu);
    connect(&window_, &FloatingWindow::showMoreInfoToggled, this, [this](bool expanded) {
        settings_->setValue("ui/show_more_info", expanded);
        RebuildMenu();
    });
    connect(&window_, &FloatingWindow::positionChanged, this, [this](const QPoint& pos) {
        settings_->setValue("ui/window_x", pos.x());
        settings_->setValue("ui/window_y", pos.y());
    });

    const QIcon app_icon = BuildAppIcon();
    QApplication::setWindowIcon(app_icon);
    tray_icon_.setIcon(app_icon);
    tray_icon_.setToolTip(QStringLiteral("TrafficMonitor"));

    connect(&tray_icon_, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger ||
                    reason == QSystemTrayIcon::DoubleClick) {
                    if (window_.isVisible()) {
                        window_.hide();
                    } else {
                        window_.show();
                        window_.raise();
                    }
                    RebuildMenu();
                }
            });

    RebuildMenu();
    tray_icon_.setContextMenu(&menu_);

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
    window_.show();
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
    if (settings_) {
        settings_->sync();
    }
}

void TrayController::OnTick() {
    const double dt_sec = std::max(0.1, static_cast<double>(elapsed_.restart()) / 1000.0);

    MonitorSnapshot snap;
    snap.net = net_monitor_.Sample(dt_sec, selected_interface_);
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

    window_.UpdateSnapshot(snap);

    const QString tip = QString("TrafficMonitor (%1)\nUP: %2  DN: %3\nCPU: %4%  MEM: %5%")
                            .arg(QString::fromStdString(snap.net.interface_name))
                            .arg(FloatingWindow::FormatSpeed(snap.net.tx_bytes_per_sec))
                            .arg(FloatingWindow::FormatSpeed(snap.net.rx_bytes_per_sec))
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

void TrayController::RebuildMenu() {
    menu_.clear();

    // Show/hide floating window
    auto* show_win_action = menu_.addAction(QStringLiteral("Show Floating Window"));
    show_win_action->setCheckable(true);
    show_win_action->setChecked(window_.isVisible());
    connect(show_win_action, &QAction::toggled, this, [this](bool visible) {
        window_.setVisible(visible);
    });

    // Show more info toggle
    auto* more_info_action = menu_.addAction(
        QString::fromStdString(current_lang_.Get("IDS_SHOW_HIDE_MORE_INFO", "Show More Info")));
    more_info_action->setCheckable(true);
    more_info_action->setChecked(window_.ShowMoreInfo());
    connect(more_info_action, &QAction::toggled, this, [this](bool checked) {
        window_.SetShowMoreInfo(checked);
        settings_->setValue("ui/show_more_info", checked);
    });

    menu_.addSeparator();

    // Network interface selector
    auto* iface_menu = menu_.addMenu(QStringLiteral("Network Interface"));
    auto* iface_group = new QActionGroup(iface_menu);
    iface_group->setExclusive(true);

    auto* auto_iface = iface_menu->addAction(QStringLiteral("Auto (All)"));
    auto_iface->setCheckable(true);
    auto_iface->setChecked(selected_interface_.empty() || selected_interface_ == "auto");
    iface_group->addAction(auto_iface);
    connect(auto_iface, &QAction::triggered, this, [this]() { SelectInterface(""); });

    for (const auto& iface : net_monitor_.AvailableInterfaces()) {
        auto* act = iface_menu->addAction(QString::fromStdString(iface));
        act->setCheckable(true);
        act->setChecked(selected_interface_ == iface);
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
        act->setChecked(name == active_skin_name_);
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
            act->setChecked(fname == active_lang_file_);
            lang_group->addAction(act);
            connect(act, &QAction::triggered, this,
                    [this, fname]() { ApplyLanguageByFile(fname); });
        }
    }

    menu_.addSeparator();

    // History dialog
    auto* history_action = menu_.addAction(QString::fromStdString(
        current_lang_.Get("IDS_OPEN_HISTORICAL_TRAFFIC", "Historical Traffic...")));
    connect(history_action, &QAction::triggered, this, &TrayController::ShowHistoryDialog);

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
        active_skin_name_ = chosen.filename().string();
        settings_->setValue("ui/skin", QString::fromStdString(active_skin_name_));
    } else {
        // Built-in minimal default layout when no skin directory is present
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
                active_lang_file_ = lang_filename;
                settings_->setValue("ui/language", QString::fromStdString(active_lang_file_));
                window_.SetLanguage(current_lang_);
                return;
            }
        }
    }
}

void TrayController::SelectInterface(const std::string& iface) {
    selected_interface_ = iface;
    settings_->setValue("network/interface", QString::fromStdString(iface));
    OnTick();
}

void TrayController::ShowHistoryDialog() {
    QDialog dlg(&window_);
    dlg.setWindowTitle(QStringLiteral("Historical Traffic"));
    dlg.resize(440, 320);

    auto* layout = new QVBoxLayout(&dlg);
    auto* table = new QTableWidget(&dlg);
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels(
        {QStringLiteral("Date"), QStringLiteral("Upload"), QStringLiteral("Download"),
         QStringLiteral("Total")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);

    const auto& records = history_store_.Records();
    table->setRowCount(static_cast<int>(records.size()));
    for (int i = 0; i < static_cast<int>(records.size()); ++i) {
        const auto& rec = records[static_cast<std::size_t>(i)];
        const QString date_str = QString("%1-%2-%3")
                                     .arg(rec.year, 4, 10, QChar('0'))
                                     .arg(rec.month, 2, 10, QChar('0'))
                                     .arg(rec.day, 2, 10, QChar('0'));
        table->setItem(i, 0, new QTableWidgetItem(date_str));
        table->setItem(i, 1,
                       new QTableWidgetItem(rec.mixed ? QStringLiteral("--")
                                                      : FloatingWindow::FormatTrafficKib(
                                                            rec.up_kib)));
        table->setItem(i, 2,
                       new QTableWidgetItem(FloatingWindow::FormatTrafficKib(rec.down_kib)));
        table->setItem(i, 3,
                       new QTableWidgetItem(FloatingWindow::FormatTrafficKib(rec.TotalKib())));
    }

    layout->addWidget(table);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::accept);
    layout->addWidget(buttons);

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
