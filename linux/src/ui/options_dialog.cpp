#include "ui/options_dialog.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace tm_linux {

OptionsDialog::OptionsDialog(const AppConfig& initial_config,
                             bool autostart_enabled,
                             const std::vector<std::string>& interfaces,
                             const std::vector<std::string>& language_files,
                             const std::vector<PluginOptionEntry>& plugins,
                             QWidget* parent)
    : QDialog(parent), working_config_(initial_config), plugins_(plugins) {
    working_config_.Clamp();
    setWindowTitle(QStringLiteral("TrafficMonitor Options"));
    resize(560, 520);

    auto* main_layout = new QVBoxLayout(this);
    auto* tabs = new QTabWidget(this);
    tabs->addTab(BuildGeneralTab(autostart_enabled, interfaces, language_files),
                 QStringLiteral("General"));
    tabs->addTab(BuildFloatingTab(), QStringLiteral("Floating Window"));
    tabs->addTab(BuildTaskbarTab(), QStringLiteral("Taskbar / Panel"));
    tabs->addTab(BuildAlertsHotkeysTab(), QStringLiteral("Alerts && Hotkeys"));
    tabs->addTab(BuildPluginsTab(plugins), QStringLiteral("Plugins"));
    main_layout->addWidget(tabs);

    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    main_layout->addWidget(buttons);
}

QWidget* OptionsDialog::BuildGeneralTab(bool autostart_enabled,
                                        const std::vector<std::string>& interfaces,
                                        const std::vector<std::string>& language_files) {
    auto* tab = new QWidget(this);
    auto* form = new QFormLayout(tab);

    autostart_cb_ = new QCheckBox(QStringLiteral("Start automatically on login"), tab);
    autostart_cb_->setChecked(autostart_enabled);
    form->addRow(QStringLiteral("Startup:"), autostart_cb_);

    check_updates_cb_ =
        new QCheckBox(QStringLiteral("Check for updates on startup (HTTPS)"), tab);
    check_updates_cb_->setChecked(working_config_.check_updates_on_startup);
    form->addRow(QStringLiteral("Updates:"), check_updates_cb_);

    lang_combo_ = new QComboBox(tab);
    for (const auto& f : language_files) {
        lang_combo_->addItem(QString::fromStdString(f), QString::fromStdString(f));
    }
    const int lang_idx = lang_combo_->findData(QString::fromStdString(working_config_.language_file));
    if (lang_idx >= 0) {
        lang_combo_->setCurrentIndex(lang_idx);
    }
    form->addRow(QStringLiteral("Language:"), lang_combo_);

    iface_combo_ = new QComboBox(tab);
    iface_combo_->addItem(QStringLiteral("Auto (All)"), QStringLiteral(""));
    for (const auto& iface : interfaces) {
        iface_combo_->addItem(QString::fromStdString(iface), QString::fromStdString(iface));
    }
    const int iface_idx =
        iface_combo_->findData(QString::fromStdString(working_config_.interface_name));
    if (iface_idx >= 0) {
        iface_combo_->setCurrentIndex(iface_idx);
    }
    form->addRow(QStringLiteral("Network Interface:"), iface_combo_);

    unit_mode_combo_ = new QComboBox(tab);
    unit_mode_combo_->addItem(QStringLiteral("Auto (B/s, KB/s, MB/s)"),
                              static_cast<int>(SpeedUnitMode::AutoBytes));
    unit_mode_combo_->addItem(QStringLiteral("Auto (b/s, Kb/s, Mb/s)"),
                              static_cast<int>(SpeedUnitMode::AutoBits));
    unit_mode_combo_->addItem(QStringLiteral("Fixed KB/s"),
                              static_cast<int>(SpeedUnitMode::FixedKB));
    unit_mode_combo_->addItem(QStringLiteral("Fixed MB/s"),
                              static_cast<int>(SpeedUnitMode::FixedMB));
    unit_mode_combo_->addItem(QStringLiteral("Fixed Kb/s"),
                              static_cast<int>(SpeedUnitMode::FixedKb));
    unit_mode_combo_->addItem(QStringLiteral("Fixed Mb/s"),
                              static_cast<int>(SpeedUnitMode::FixedMb));
    const int unit_idx = unit_mode_combo_->findData(static_cast<int>(working_config_.unit_mode));
    if (unit_idx >= 0) {
        unit_mode_combo_->setCurrentIndex(unit_idx);
    }
    form->addRow(QStringLiteral("Speed Unit:"), unit_mode_combo_);

    short_unit_cb_ = new QCheckBox(QStringLiteral("Use compact unit suffix (K/M/G)"), tab);
    short_unit_cb_->setChecked(working_config_.short_unit);
    form->addRow(QString(), short_unit_cb_);

    swap_up_down_cb_ = new QCheckBox(QStringLiteral("Swap Upload / Download positions"), tab);
    swap_up_down_cb_->setChecked(working_config_.swap_up_down);
    form->addRow(QString(), swap_up_down_cb_);

    return tab;
}

QWidget* OptionsDialog::BuildFloatingTab() {
    auto* tab = new QWidget(this);
    auto* vbox = new QVBoxLayout(tab);

    // Opacity
    auto* op_row = new QHBoxLayout();
    op_row->addWidget(new QLabel(QStringLiteral("Opacity:"), tab));
    opacity_slider_ = new QSlider(Qt::Horizontal, tab);
    opacity_slider_->setRange(20, 100);
    const int init_pct = static_cast<int>(std::round(working_config_.opacity * 100.0));
    opacity_slider_->setValue(init_pct);
    opacity_label_ = new QLabel(QString::number(init_pct) + "%", tab);
    opacity_label_->setMinimumWidth(42);
    connect(opacity_slider_, &QSlider::valueChanged, this, [this](int val) {
        opacity_label_->setText(QString::number(val) + "%");
        emit opacityPreviewChanged(static_cast<double>(val) / 100.0);
    });
    op_row->addWidget(opacity_slider_);
    op_row->addWidget(opacity_label_);
    vbox->addLayout(op_row);

    // Behavior flags
    auto* behavior_box = new QGroupBox(QStringLiteral("Window Behavior"), tab);
    auto* bgrid = new QGridLayout(behavior_box);
    always_on_top_cb_ = new QCheckBox(QStringLiteral("Always on top"), behavior_box);
    always_on_top_cb_->setChecked(working_config_.always_on_top);
    lock_position_cb_ = new QCheckBox(QStringLiteral("Lock window position"), behavior_box);
    lock_position_cb_->setChecked(working_config_.lock_position);
    mouse_through_cb_ = new QCheckBox(QStringLiteral("Mouse-through (click-through)"), behavior_box);
    mouse_through_cb_->setChecked(working_config_.mouse_through);
    snap_to_edges_cb_ = new QCheckBox(QStringLiteral("Snap to screen edges"), behavior_box);
    snap_to_edges_cb_->setChecked(working_config_.snap_to_edges);
    hide_fullscreen_cb_ =
        new QCheckBox(QStringLiteral("Hide when fullscreen app is active"), behavior_box);
    hide_fullscreen_cb_->setChecked(working_config_.hide_when_fullscreen);

    bgrid->addWidget(always_on_top_cb_, 0, 0);
    bgrid->addWidget(lock_position_cb_, 0, 1);
    bgrid->addWidget(mouse_through_cb_, 1, 0);
    bgrid->addWidget(snap_to_edges_cb_, 1, 1);
    bgrid->addWidget(hide_fullscreen_cb_, 2, 0, 1, 2);
    vbox->addWidget(behavior_box);

    // Font
    auto* font_box = new QGroupBox(QStringLiteral("Font Override"), tab);
    auto* frow = new QHBoxLayout(font_box);
    custom_font_cb_ = new QCheckBox(QStringLiteral("Custom font"), font_box);
    custom_font_cb_->setChecked(working_config_.use_custom_font);
    font_combo_ = new QFontComboBox(font_box);
    if (!working_config_.font_family.empty()) {
        font_combo_->setCurrentFont(QFont(QString::fromStdString(working_config_.font_family)));
    }
    font_size_spin_ = new QSpinBox(font_box);
    font_size_spin_->setRange(7, 48);
    font_size_spin_->setValue(working_config_.font_size);
    font_size_spin_->setSuffix(QStringLiteral(" pt"));
    frow->addWidget(custom_font_cb_);
    frow->addWidget(font_combo_, 1);
    frow->addWidget(font_size_spin_);
    vbox->addWidget(font_box);

    // Colors
    auto* color_box = new QGroupBox(QStringLiteral("Color Override"), tab);
    auto* cgrid = new QGridLayout(color_box);
    custom_colors_cb_ = new QCheckBox(QStringLiteral("Use custom background & text colors"),
                                      color_box);
    custom_colors_cb_->setChecked(working_config_.use_custom_colors);
    cgrid->addWidget(custom_colors_cb_, 0, 0, 1, 4);

    bg_color_btn_ = new QPushButton(QStringLiteral("Background"), color_box);
    UpdateColorButton(bg_color_btn_, working_config_.bg_color);
    connect(bg_color_btn_, &QPushButton::clicked, this,
            [this]() { PickColor(working_config_.bg_color, bg_color_btn_); });
    cgrid->addWidget(bg_color_btn_, 1, 0);

    const std::pair<DisplayItem, const char*> color_items[] = {
        {DisplayItem::Up, "Upload"},      {DisplayItem::Down, "Download"},
        {DisplayItem::Cpu, "CPU"},        {DisplayItem::Memory, "Memory"},
        {DisplayItem::GpuUsage, "GPU"},   {DisplayItem::CpuTemp, "CPU Temp"},
        {DisplayItem::GpuTemp, "GPU Temp"},
    };
    int idx = 1;
    for (const auto& [item, label] : color_items) {
        auto* btn = new QPushButton(QString::fromLatin1(label), color_box);
        RgbColor cur{235, 240, 248};
        auto it = working_config_.text_colors.find(item);
        if (it != working_config_.text_colors.end()) {
            cur = it->second;
        }
        UpdateColorButton(btn, cur);
        connect(btn, &QPushButton::clicked, this, [this, item, btn]() {
            RgbColor& slot = working_config_.text_colors[item];
            if (slot.r == 0 && slot.g == 0 && slot.b == 0) {
                slot = RgbColor{235, 240, 248};
            }
            PickColor(slot, btn);
        });
        item_color_btns_[item] = btn;
        cgrid->addWidget(btn, 1 + (idx / 4), idx % 4);
        ++idx;
    }
    vbox->addWidget(color_box);
    vbox->addStretch();
    return tab;
}

QWidget* OptionsDialog::BuildTaskbarTab() {
    auto* tab = new QWidget(this);
    auto* vbox = new QVBoxLayout(tab);

    show_taskbar_cb_ = new QCheckBox(QStringLiteral("Enable docked Taskbar / Panel bar"), tab);
    show_taskbar_cb_->setChecked(working_config_.show_taskbar_window);
    vbox->addWidget(show_taskbar_cb_);

    auto* form = new QFormLayout();
    taskbar_pos_combo_ = new QComboBox(tab);
    taskbar_pos_combo_->addItem(QStringLiteral("Top Edge"),
                                static_cast<int>(TaskbarPosition::Top));
    taskbar_pos_combo_->addItem(QStringLiteral("Bottom Edge"),
                                static_cast<int>(TaskbarPosition::Bottom));
    taskbar_pos_combo_->setCurrentIndex(
        working_config_.taskbar_position == TaskbarPosition::Bottom ? 1 : 0);
    form->addRow(QStringLiteral("Position:"), taskbar_pos_combo_);

    taskbar_theme_combo_ = new QComboBox(tab);
    taskbar_theme_combo_->addItem(QStringLiteral("Auto"), static_cast<int>(TaskbarTheme::Auto));
    taskbar_theme_combo_->addItem(QStringLiteral("Dark"), static_cast<int>(TaskbarTheme::Dark));
    taskbar_theme_combo_->addItem(QStringLiteral("Light"), static_cast<int>(TaskbarTheme::Light));
    taskbar_theme_combo_->addItem(QStringLiteral("Custom"),
                                  static_cast<int>(TaskbarTheme::Custom));
    const int theme_idx =
        taskbar_theme_combo_->findData(static_cast<int>(working_config_.taskbar_theme));
    if (theme_idx >= 0) {
        taskbar_theme_combo_->setCurrentIndex(theme_idx);
    }
    form->addRow(QStringLiteral("Theme:"), taskbar_theme_combo_);

    auto* crow = new QHBoxLayout();
    taskbar_bg_btn_ = new QPushButton(QStringLiteral("Background Color"), tab);
    UpdateColorButton(taskbar_bg_btn_, working_config_.taskbar_bg_color);
    connect(taskbar_bg_btn_, &QPushButton::clicked, this,
            [this]() { PickColor(working_config_.taskbar_bg_color, taskbar_bg_btn_); });
    taskbar_text_btn_ = new QPushButton(QStringLiteral("Text Color"), tab);
    UpdateColorButton(taskbar_text_btn_, working_config_.taskbar_text_color);
    connect(taskbar_text_btn_, &QPushButton::clicked, this,
            [this]() { PickColor(working_config_.taskbar_text_color, taskbar_text_btn_); });
    crow->addWidget(taskbar_bg_btn_);
    crow->addWidget(taskbar_text_btn_);
    form->addRow(QStringLiteral("Custom Colors:"), crow);
    vbox->addLayout(form);

    auto* items_box = new QGroupBox(QStringLiteral("Visible Taskbar Items"), tab);
    auto* igrid = new QGridLayout(items_box);
    const std::pair<const char*, const char*> available[] = {
        {"up", "Upload Speed"},          {"down", "Download Speed"},
        {"cpu", "CPU Usage"},            {"memory", "Memory Usage"},
        {"gpu_usage", "GPU Usage"},      {"cpu_temperature", "CPU Temp"},
        {"gpu_temperature", "GPU Temp"}, {"today_traffic", "Today Traffic"},
    };
    int i = 0;
    for (const auto& [key, label] : available) {
        auto* cb = new QCheckBox(QString::fromLatin1(label), items_box);
        const bool checked =
            std::find(working_config_.visible_items.begin(), working_config_.visible_items.end(),
                      std::string(key)) != working_config_.visible_items.end();
        cb->setChecked(checked);
        taskbar_item_cbs_[key] = cb;
        igrid->addWidget(cb, i / 2, i % 2);
        ++i;
    }
    vbox->addWidget(items_box);
    vbox->addStretch();
    return tab;
}

QWidget* OptionsDialog::BuildAlertsHotkeysTab() {
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* container = new QWidget(scroll);
    auto* vbox = new QVBoxLayout(container);

    // Alerts
    auto* alerts_box = new QGroupBox(QStringLiteral("Threshold Alerts"), container);
    auto* agrid = new QGridLayout(alerts_box);

    auto add_rule = [&](int row, const QString& label, bool enabled, int val, int min_v, int max_v,
                        const QString& suffix, QCheckBox*& cb, QSpinBox*& spin) {
        cb = new QCheckBox(label, alerts_box);
        cb->setChecked(enabled);
        spin = new QSpinBox(alerts_box);
        spin->setRange(min_v, max_v);
        spin->setValue(val);
        spin->setSuffix(suffix);
        agrid->addWidget(cb, row, 0);
        agrid->addWidget(spin, row, 1);
    };

    add_rule(0, QStringLiteral("Daily traffic limit"), working_config_.alert_daily_traffic_enabled,
             static_cast<int>(std::min<uint64_t>(working_config_.alert_daily_traffic_mib, 1048576)),
             1, 1048576, QStringLiteral(" MiB"), alert_traffic_cb_, alert_traffic_spin_);
    add_rule(1, QStringLiteral("CPU temperature"), working_config_.alert_cpu_temp_enabled,
             working_config_.alert_cpu_temp_c, 30, 120, QStringLiteral(" °C"), alert_cpu_temp_cb_,
             alert_cpu_temp_spin_);
    add_rule(2, QStringLiteral("GPU temperature"), working_config_.alert_gpu_temp_enabled,
             working_config_.alert_gpu_temp_c, 30, 120, QStringLiteral(" °C"), alert_gpu_temp_cb_,
             alert_gpu_temp_spin_);
    add_rule(3, QStringLiteral("HDD temperature"), working_config_.alert_hdd_temp_enabled,
             working_config_.alert_hdd_temp_c, 30, 100, QStringLiteral(" °C"), alert_hdd_temp_cb_,
             alert_hdd_temp_spin_);
    add_rule(4, QStringLiteral("Mainboard temperature"),
             working_config_.alert_mainboard_temp_enabled, working_config_.alert_mainboard_temp_c,
             30, 110, QStringLiteral(" °C"), alert_mb_temp_cb_, alert_mb_temp_spin_);
    add_rule(5, QStringLiteral("CPU usage"), working_config_.alert_cpu_usage_enabled,
             working_config_.alert_cpu_usage_pct, 10, 100, QStringLiteral(" %"),
             alert_cpu_usage_cb_, alert_cpu_usage_spin_);
    add_rule(6, QStringLiteral("Memory usage"), working_config_.alert_mem_usage_enabled,
             working_config_.alert_mem_usage_pct, 10, 100, QStringLiteral(" %"),
             alert_mem_usage_cb_, alert_mem_usage_spin_);

    agrid->addWidget(new QLabel(QStringLiteral("Alert cooldown:"), alerts_box), 7, 0);
    alert_cooldown_spin_ = new QSpinBox(alerts_box);
    alert_cooldown_spin_->setRange(10, 86400);
    alert_cooldown_spin_->setValue(working_config_.alert_cooldown_seconds);
    alert_cooldown_spin_->setSuffix(QStringLiteral(" s"));
    agrid->addWidget(alert_cooldown_spin_, 7, 1);
    vbox->addWidget(alerts_box);

    // Hotkeys
    auto* hk_box = new QGroupBox(QStringLiteral("Global Hotkeys"), container);
    auto* hform = new QFormLayout(hk_box);
    auto make_hk = [&](const std::string& seq) {
        auto* edit = new QKeySequenceEdit(QKeySequence(QString::fromStdString(seq)), hk_box);
        edit->setMaximumSequenceLength(1);
        return edit;
    };
    hk_toggle_floating_ = make_hk(working_config_.hotkey_toggle_floating);
    hk_toggle_taskbar_ = make_hk(working_config_.hotkey_toggle_taskbar);
    hk_toggle_mouse_through_ = make_hk(working_config_.hotkey_toggle_mouse_through);
    hk_toggle_lock_pos_ = make_hk(working_config_.hotkey_toggle_lock_position);
    hk_open_options_ = make_hk(working_config_.hotkey_open_options);
    hk_open_history_ = make_hk(working_config_.hotkey_open_history);

    hform->addRow(QStringLiteral("Toggle Floating Window:"), hk_toggle_floating_);
    hform->addRow(QStringLiteral("Toggle Taskbar Bar:"), hk_toggle_taskbar_);
    hform->addRow(QStringLiteral("Toggle Mouse-Through:"), hk_toggle_mouse_through_);
    hform->addRow(QStringLiteral("Toggle Lock Position:"), hk_toggle_lock_pos_);
    hform->addRow(QStringLiteral("Open Options:"), hk_open_options_);
    hform->addRow(QStringLiteral("Open History:"), hk_open_history_);
    vbox->addWidget(hk_box);

    scroll->setWidget(container);
    return scroll;
}

QWidget* OptionsDialog::BuildPluginsTab(const std::vector<PluginOptionEntry>& plugins) {
    auto* tab = new QWidget(this);
    auto* vbox = new QVBoxLayout(tab);

    plugin_list_ = new QListWidget(tab);
    for (const auto& p : plugins) {
        const QString text = QString::fromStdString(
            p.description.empty() ? p.name : (p.name + " — " + p.description));
        auto* item = new QListWidgetItem(text, plugin_list_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(p.enabled ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, QString::fromStdString(p.id));
    }
    if (plugins.empty()) {
        auto* empty_item =
            new QListWidgetItem(QStringLiteral("No plugins installed."), plugin_list_);
        empty_item->setFlags(Qt::NoItemFlags);
    }
    vbox->addWidget(plugin_list_);

    plugin_opts_btn_ = new QPushButton(QStringLiteral("Plugin Options..."), tab);
    plugin_opts_btn_->setEnabled(false);
    connect(plugin_list_, &QListWidget::currentRowChanged, this, [this](int row) {
        const bool ok =
            row >= 0 && row < static_cast<int>(plugins_.size()) && plugins_[row].has_options;
        plugin_opts_btn_->setEnabled(ok);
    });
    connect(plugin_opts_btn_, &QPushButton::clicked, this, [this]() {
        const int row = plugin_list_->currentRow();
        if (row >= 0 && row < static_cast<int>(plugins_.size())) {
            emit pluginOptionsRequested(plugins_[row].id);
        }
    });
    vbox->addWidget(plugin_opts_btn_);
    return tab;
}

void OptionsDialog::UpdateColorButton(QPushButton* btn, const RgbColor& color) {
    const QString hex = QString::fromStdString(RgbToHex(color));
    const int luma = (color.r * 299 + color.g * 587 + color.b * 114) / 1000;
    const QString fg = (luma > 128) ? QStringLiteral("#000000") : QStringLiteral("#ffffff");
    btn->setStyleSheet(QString("background-color: %1; color: %2;").arg(hex, fg));
}

void OptionsDialog::PickColor(RgbColor& target, QPushButton* btn) {
    const QColor chosen =
        QColorDialog::getColor(QColor(target.r, target.g, target.b), this, QStringLiteral("Pick Color"));
    if (chosen.isValid()) {
        target.r = static_cast<uint8_t>(chosen.red());
        target.g = static_cast<uint8_t>(chosen.green());
        target.b = static_cast<uint8_t>(chosen.blue());
        UpdateColorButton(btn, target);
    }
}

AppConfig OptionsDialog::ResultConfig() const {
    AppConfig cfg = working_config_;

    cfg.check_updates_on_startup = check_updates_cb_->isChecked();
    if (lang_combo_->currentIndex() >= 0) {
        cfg.language_file = lang_combo_->currentData().toString().toStdString();
    }
    if (iface_combo_->currentIndex() >= 0) {
        cfg.interface_name = iface_combo_->currentData().toString().toStdString();
    }
    cfg.unit_mode = static_cast<SpeedUnitMode>(unit_mode_combo_->currentData().toInt());
    cfg.short_unit = short_unit_cb_->isChecked();
    cfg.swap_up_down = swap_up_down_cb_->isChecked();

    cfg.opacity = static_cast<double>(opacity_slider_->value()) / 100.0;
    cfg.always_on_top = always_on_top_cb_->isChecked();
    cfg.lock_position = lock_position_cb_->isChecked();
    cfg.mouse_through = mouse_through_cb_->isChecked();
    cfg.snap_to_edges = snap_to_edges_cb_->isChecked();
    cfg.hide_when_fullscreen = hide_fullscreen_cb_->isChecked();
    cfg.use_custom_font = custom_font_cb_->isChecked();
    cfg.font_family = font_combo_->currentFont().family().toStdString();
    cfg.font_size = font_size_spin_->value();
    cfg.use_custom_colors = custom_colors_cb_->isChecked();

    cfg.show_taskbar_window = show_taskbar_cb_->isChecked();
    cfg.taskbar_position = static_cast<TaskbarPosition>(taskbar_pos_combo_->currentData().toInt());
    cfg.taskbar_theme = static_cast<TaskbarTheme>(taskbar_theme_combo_->currentData().toInt());
    cfg.visible_items.clear();
    for (const auto& [key, cb] : taskbar_item_cbs_) {
        if (cb->isChecked()) {
            cfg.visible_items.push_back(key);
        }
    }

    cfg.alert_daily_traffic_enabled = alert_traffic_cb_->isChecked();
    cfg.alert_daily_traffic_mib = static_cast<uint64_t>(alert_traffic_spin_->value());
    cfg.alert_cpu_temp_enabled = alert_cpu_temp_cb_->isChecked();
    cfg.alert_cpu_temp_c = alert_cpu_temp_spin_->value();
    cfg.alert_gpu_temp_enabled = alert_gpu_temp_cb_->isChecked();
    cfg.alert_gpu_temp_c = alert_gpu_temp_spin_->value();
    cfg.alert_hdd_temp_enabled = alert_hdd_temp_cb_->isChecked();
    cfg.alert_hdd_temp_c = alert_hdd_temp_spin_->value();
    cfg.alert_mainboard_temp_enabled = alert_mb_temp_cb_->isChecked();
    cfg.alert_mainboard_temp_c = alert_mb_temp_spin_->value();
    cfg.alert_cpu_usage_enabled = alert_cpu_usage_cb_->isChecked();
    cfg.alert_cpu_usage_pct = alert_cpu_usage_spin_->value();
    cfg.alert_mem_usage_enabled = alert_mem_usage_cb_->isChecked();
    cfg.alert_mem_usage_pct = alert_mem_usage_spin_->value();
    cfg.alert_cooldown_seconds = alert_cooldown_spin_->value();

    cfg.hotkey_toggle_floating =
        hk_toggle_floating_->keySequence().toString(QKeySequence::PortableText).toStdString();
    cfg.hotkey_toggle_taskbar =
        hk_toggle_taskbar_->keySequence().toString(QKeySequence::PortableText).toStdString();
    cfg.hotkey_toggle_mouse_through =
        hk_toggle_mouse_through_->keySequence().toString(QKeySequence::PortableText).toStdString();
    cfg.hotkey_toggle_lock_position =
        hk_toggle_lock_pos_->keySequence().toString(QKeySequence::PortableText).toStdString();
    cfg.hotkey_open_options =
        hk_open_options_->keySequence().toString(QKeySequence::PortableText).toStdString();
    cfg.hotkey_open_history =
        hk_open_history_->keySequence().toString(QKeySequence::PortableText).toStdString();

    cfg.disabled_plugins.clear();
    for (int i = 0; i < plugin_list_->count(); ++i) {
        const auto* item = plugin_list_->item(i);
        const std::string id = item->data(Qt::UserRole).toString().toStdString();
        if (!id.empty() && item->checkState() != Qt::Checked) {
            cfg.SetPluginDisabled(id, true);
        }
    }

    cfg.Clamp();
    return cfg;
}

bool OptionsDialog::AutostartEnabled() const {
    return autostart_cb_ ? autostart_cb_->isChecked() : false;
}

}  // namespace tm_linux
