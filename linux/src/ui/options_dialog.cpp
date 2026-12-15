#include "ui/options_dialog.h"

#include <QColorDialog>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QScreen>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace tm_linux {

namespace {

struct TaskbarItemMeta {
    const char* key;
    const char* lang_key;
    const char* fallback;
};

constexpr TaskbarItemMeta kAllTaskbarItems[] = {
    {"up", "IDS_UPLOAD", "Upload"},
    {"down", "IDS_DOWNLOAD", "Download"},
    {"total_speed", "IDS_TOTAL_NET_SPEED", "Total speed"},
    {"cpu", "IDS_CPU_USAGE", "CPU usage"},
    {"memory", "IDS_MEMORY_USAGE", "Memory usage"},
    {"gpu_usage", "IDS_GPU_USAGE", "GPU usage"},
    {"hdd_usage", "IDS_HDD_USAGE", "Hard Disk usage"},
    {"cpu_temperature", "IDS_CPU_TEMPERATURE", "CPU Temperature"},
    {"gpu_temperature", "IDS_GPU_TEMPERATURE", "GPU Temperature"},
    {"hdd_temperature", "IDS_HDD_TEMPERATURE", "Hard Disk Temperature"},
    {"main_board_temperature", "IDS_MAINBOARD_TEMPERATURE", "Main Board Temperature"},
    {"cpu_freq", "IDS_CPU_FREQ", "CPU Freq"},
    {"today_traffic", "IDS_TRAFFIC_USED_TODAY", "Traffic used today"},
};

}  // namespace

OptionsDialog::OptionsDialog(const AppConfig& initial_config,
                             bool autostart_enabled,
                             const std::vector<std::string>& interfaces,
                             const std::vector<std::string>& language_files,
                             const std::vector<PluginOptionEntry>& plugins,
                             const LanguagePack& lang,
                             const std::filesystem::path& config_dir,
                             const std::filesystem::path& user_plugins_dir,
                             int initial_tab,
                             QWidget* parent)
    : QDialog(parent),
      working_config_(initial_config),
      lang_(lang),
      config_dir_(config_dir),
      user_plugins_dir_(user_plugins_dir),
      plugins_(plugins) {
    working_config_.Clamp();
    setWindowTitle(
        QString::fromStdString(lang_.GetClean("TXT_TITLE_OPTION", "Option Settings")));
    resize(620, 580);

    auto* main_layout = new QVBoxLayout(this);
    tabs_ = new QTabWidget(this);
    tabs_->addTab(
        BuildMainWindowTab(),
        QString::fromStdString(lang_.GetClean("IDS_MAIN_WINDOW_SETTINGS", "Main Window Settings")));
    tabs_->addTab(
        BuildTaskbarTab(),
        QString::fromStdString(
            lang_.GetClean("IDS_TASKBAR_WINDOW_SETTINGS", "Taskbar Window Settings")));
    tabs_->addTab(
        BuildGeneralTab(autostart_enabled, interfaces, language_files),
        QString::fromStdString(lang_.GetClean("IDS_GENERAL_SETTINGS", "General Settings")));
    tabs_->addTab(BuildAlertsHotkeysTab(), QStringLiteral("Alerts && Hotkeys"));
    tabs_->addTab(
        BuildPluginsTab(plugins),
        QString::fromStdString(lang_.GetClean("TXT_TITLE_PLUGIN_MANAGE", "Plug-in Manage")));

    if (initial_tab >= 0 && initial_tab < tabs_->count()) {
        tabs_->setCurrentIndex(initial_tab);
    }
    main_layout->addWidget(tabs_);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (auto* apply_btn = buttons->button(QDialogButtonBox::Apply)) {
        connect(apply_btn, &QPushButton::clicked, this, [this]() {
            emit applyRequested(ResultConfig(), AutostartEnabled());
        });
    }
    main_layout->addWidget(buttons);
}

void OptionsDialog::PopulateDoubleClickCombo(QComboBox* combo, DoubleClickAction current) const {
    combo->addItem(
        QString::fromStdString(
            lang_.GetClean("IDS_OPEN_CONNECTION_DETIAL", "Open connection details")),
        static_cast<int>(DoubleClickAction::OpenConnectionDetails));
    combo->addItem(
        QString::fromStdString(
            lang_.GetClean("IDS_OPEN_HISTORICAL_TRAFFIC", "Open historical traffic statistics")),
        static_cast<int>(DoubleClickAction::OpenHistory));
    combo->addItem(
        QString::fromStdString(lang_.GetClean("IDS_SHOW_HIDE_MORE_INFO", "Show/hide more info")),
        static_cast<int>(DoubleClickAction::ShowMoreInfo));
    combo->addItem(
        QString::fromStdString(lang_.GetClean("IDS_OPEN_OPTION_SETTINGS", "Open option settings")),
        static_cast<int>(DoubleClickAction::OpenOptions));
    combo->addItem(
        QString::fromStdString(lang_.GetClean("IDS_OPEN_TASK_MANAGER", "Open task manager")),
        static_cast<int>(DoubleClickAction::OpenTaskManager));
    combo->addItem(QString::fromStdString(lang_.GetClean("IDS_CHANGE_SKIN", "Change skin")),
                   static_cast<int>(DoubleClickAction::ChangeSkin));
    combo->addItem(QString::fromStdString(lang_.GetClean("IDS_NONE", "None")),
                   static_cast<int>(DoubleClickAction::None));

    const int idx = combo->findData(static_cast<int>(current));
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
}

QWidget* OptionsDialog::BuildMainWindowTab() {
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* tab = new QWidget(scroll);
    auto* vbox = new QVBoxLayout(tab);

    // Opacity
    auto* op_row = new QHBoxLayout();
    op_row->addWidget(
        new QLabel(QString::fromStdString(lang_.GetClean("TXT_WINDOW_OPACITY", "Opacity")) + ":",
                   tab));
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
    always_on_top_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_ALWAYS_ON_TOP_CHECK", "Always on top")),
        behavior_box);
    always_on_top_cb_->setChecked(working_config_.always_on_top);
    lock_position_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_LOCK_WINDOW_POS_CHECK", "Lock window position")),
        behavior_box);
    lock_position_cb_->setChecked(working_config_.lock_position);
    mouse_through_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_MOUSE_PENETRATE_CHECK", "Mouse penetrate")),
        behavior_box);
    mouse_through_cb_->setChecked(working_config_.mouse_through);
    snap_to_edges_cb_ = new QCheckBox(QStringLiteral("Snap to screen edges"), behavior_box);
    snap_to_edges_cb_->setChecked(working_config_.snap_to_edges);
    allow_out_of_border_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_ALOW_OUT_OF_BORDER_CHECK", "Allow out of screen boundaries")),
        behavior_box);
    allow_out_of_border_cb_->setChecked(working_config_.allow_out_of_border);
    hide_fullscreen_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_FULLSCREEN_HIDE_CHECK",
                                              "Hide main window when full screen")),
        behavior_box);
    hide_fullscreen_cb_->setChecked(working_config_.hide_when_fullscreen);
    show_tooltip_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_SHOW_TOOL_TIP_CHK", "Show mouse tooltip")),
        behavior_box);
    show_tooltip_cb_->setChecked(working_config_.show_tool_tip);

    bgrid->addWidget(always_on_top_cb_, 0, 0);
    bgrid->addWidget(lock_position_cb_, 0, 1);
    bgrid->addWidget(mouse_through_cb_, 1, 0);
    bgrid->addWidget(snap_to_edges_cb_, 1, 1);
    bgrid->addWidget(allow_out_of_border_cb_, 2, 0);
    bgrid->addWidget(show_tooltip_cb_, 2, 1);
    bgrid->addWidget(hide_fullscreen_cb_, 3, 0, 1, 2);

    auto* dbl_row = new QHBoxLayout();
    dbl_row->addWidget(new QLabel(
        QString::fromStdString(lang_.GetClean("TXT_DOUBLE_CLICK_ACTION", "Double click action:")),
        behavior_box));
    double_click_combo_ = new QComboBox(behavior_box);
    PopulateDoubleClickCombo(double_click_combo_, working_config_.double_click_action);
    dbl_row->addWidget(double_click_combo_, 1);
    bgrid->addLayout(dbl_row, 4, 0, 1, 2);
    vbox->addWidget(behavior_box);

    // Units & Display
    auto* unit_box = new QGroupBox(
        QString::fromStdString(lang_.GetClean("TXT_UNIT_SETTINGS", "Unit Settings")), tab);
    auto* uform = new QFormLayout(unit_box);

    unit_mode_combo_ = new QComboBox(unit_box);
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
    uform->addRow(
        QString::fromStdString(lang_.GetClean("TXT_UNIT_SELECTION", "Unit selection:")),
        unit_mode_combo_);

    mem_display_combo_ = new QComboBox(unit_box);
    mem_display_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_USAGE_PERCENTAGE", "Used Percentage")),
        static_cast<int>(MemoryDisplayMode::UsagePercent));
    mem_display_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_MEMORY_USED", "Memory used")),
        static_cast<int>(MemoryDisplayMode::Used));
    mem_display_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_MEMORY_AVAILABLE", "Memory available")),
        static_cast<int>(MemoryDisplayMode::Available));
    const int mem_idx =
        mem_display_combo_->findData(static_cast<int>(working_config_.memory_display_mode));
    if (mem_idx >= 0) {
        mem_display_combo_->setCurrentIndex(mem_idx);
    }
    uform->addRow(
        QString::fromStdString(lang_.GetClean("TXT_MEMORY_DISPLAY_MODE", "Memory display mode:")),
        mem_display_combo_);

    auto* ugrid = new QGridLayout();
    short_unit_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_SPEED_SHORT_MODE_CHECK", "Short mode for netspeed display")),
        unit_box);
    short_unit_cb_->setChecked(working_config_.short_unit);
    hide_unit_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_HIDE_UNIT_CHECK", "Don't show speed unit")),
        unit_box);
    hide_unit_cb_->setChecked(working_config_.hide_unit);
    hide_percent_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_HIDE_PERCENTAGE_CHECK", "Don't show percent")),
        unit_box);
    hide_percent_cb_->setChecked(working_config_.hide_percent);
    separate_space_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_SEPARATE_VALUE_UNIT_CHECK", "Separate value and unit with space")),
        unit_box);
    separate_space_cb_->setChecked(working_config_.separate_value_unit_with_space);
    swap_up_down_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_SWITCH_UP_DOWN_CHECK", "Swap the position of upload and download")),
        unit_box);
    swap_up_down_cb_->setChecked(working_config_.swap_up_down);
    ugrid->addWidget(short_unit_cb_, 0, 0);
    ugrid->addWidget(hide_unit_cb_, 0, 1);
    ugrid->addWidget(hide_percent_cb_, 1, 0);
    ugrid->addWidget(separate_space_cb_, 1, 1);
    ugrid->addWidget(swap_up_down_cb_, 2, 0, 1, 2);
    uform->addRow(ugrid);

    auto* disp_txt_btn = new QPushButton(
        QString::fromStdString(
            lang_.GetClean("TXT_DISPLAY_TEXT_SETTING_BUTTON", "Display Text settings...")),
        unit_box);
    connect(disp_txt_btn, &QPushButton::clicked, this, &OptionsDialog::OpenDisplayTextDialog);
    uform->addRow(disp_txt_btn);
    vbox->addWidget(unit_box);

    // Font & Colors
    auto* font_box = new QGroupBox(
        QString::fromStdString(lang_.GetClean("TXT_COLOR_AND_FONT", "Color and Font")), tab);
    auto* fvbox = new QVBoxLayout(font_box);
    auto* frow = new QHBoxLayout();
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
    fvbox->addLayout(frow);

    custom_colors_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_SPECIFY_EACH_ITEM_COLOR_CHECK", "Specify colors for each item")),
        font_box);
    custom_colors_cb_->setChecked(working_config_.use_custom_colors);
    fvbox->addWidget(custom_colors_cb_);

    auto* cgrid = new QGridLayout();
    bg_color_btn_ = new QPushButton(QStringLiteral("Background"), font_box);
    UpdateColorButton(bg_color_btn_, working_config_.bg_color);
    connect(bg_color_btn_, &QPushButton::clicked, this,
            [this]() { PickColor(working_config_.bg_color, bg_color_btn_); });
    cgrid->addWidget(bg_color_btn_, 0, 0);

    const std::pair<DisplayItem, const char*> color_items[] = {
        {DisplayItem::Up, "Upload"},      {DisplayItem::Down, "Download"},
        {DisplayItem::Cpu, "CPU"},        {DisplayItem::Memory, "Memory"},
        {DisplayItem::GpuUsage, "GPU"},   {DisplayItem::CpuTemp, "CPU Temp"},
        {DisplayItem::GpuTemp, "GPU Temp"},
    };
    int idx = 1;
    for (const auto& [item, label] : color_items) {
        auto* btn = new QPushButton(QString::fromLatin1(label), font_box);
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
        cgrid->addWidget(btn, idx / 4, idx % 4);
        ++idx;
    }
    fvbox->addLayout(cgrid);
    vbox->addWidget(font_box);

    scroll->setWidget(tab);
    return scroll;
}

void OptionsDialog::OpenDisplayTextDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle(QString::fromStdString(
        lang_.GetClean("TXT_TITLE_DISPLAY_TEXT_SETTING", "Display Text Settings")));
    auto* vbox = new QVBoxLayout(&dlg);
    auto* form = new QFormLayout();

    const std::pair<DisplayItem, const char*> items[] = {
        {DisplayItem::Up, "Upload (UP):"},
        {DisplayItem::Down, "Download (DN):"},
        {DisplayItem::TotalSpeed, "Total Speed:"},
        {DisplayItem::Cpu, "CPU:"},
        {DisplayItem::Memory, "Memory (MEM):"},
        {DisplayItem::GpuUsage, "GPU:"},
        {DisplayItem::HddUsage, "HDD:"},
        {DisplayItem::CpuTemp, "CPU Temp:"},
        {DisplayItem::GpuTemp, "GPU Temp:"},
        {DisplayItem::HddTemp, "HDD Temp:"},
        {DisplayItem::MainBoardTemp, "Mainboard Temp:"},
        {DisplayItem::CpuFreq, "CPU Freq:"},
        {DisplayItem::TodayTraffic, "Today Traffic:"},
    };

    std::map<DisplayItem, QLineEdit*> edits;
    for (const auto& [item, lbl] : items) {
        auto* ed = new QLineEdit(&dlg);
        auto it = working_config_.display_text.find(item);
        if (it != working_config_.display_text.end()) {
            ed->setText(QString::fromStdString(it->second));
        }
        ed->setPlaceholderText(QStringLiteral("(Default)"));
        edits[item] = ed;
        form->addRow(QString::fromLatin1(lbl), ed);
    }
    vbox->addLayout(form);

    auto* row = new QHBoxLayout();
    auto* restore_btn = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_RESTORE_DEFAULT", "Restore Default for All")),
        &dlg);
    connect(restore_btn, &QPushButton::clicked, &dlg, [&edits]() {
        for (auto& [_, ed] : edits) {
            ed->clear();
        }
    });
    row->addWidget(restore_btn);
    row->addStretch();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    row->addWidget(buttons);
    vbox->addLayout(row);

    if (dlg.exec() == QDialog::Accepted) {
        working_config_.display_text.clear();
        for (const auto& [item, ed] : edits) {
            const std::string val = ed->text().toStdString();
            if (!val.empty()) {
                working_config_.display_text[item] = val;
            }
        }
    }
}

void OptionsDialog::PopulateTaskbarItemsList(const std::vector<std::string>& visible_items) {
    taskbar_items_list_->clear();

    auto label_for = [this](const std::string& key) -> QString {
        for (const auto& m : kAllTaskbarItems) {
            if (key == m.key) {
                return QString::fromStdString(lang_.GetClean(m.lang_key, m.fallback));
            }
        }
        return QString::fromStdString(key);
    };

    // Checked items first in configured order
    for (const auto& key : visible_items) {
        auto* item = new QListWidgetItem(label_for(key), taskbar_items_list_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
        item->setData(Qt::UserRole, QString::fromStdString(key));
    }
    // Remaining unchecked items
    for (const auto& m : kAllTaskbarItems) {
        if (std::find(visible_items.begin(), visible_items.end(), std::string(m.key)) ==
            visible_items.end()) {
            auto* item = new QListWidgetItem(
                QString::fromStdString(lang_.GetClean(m.lang_key, m.fallback)),
                taskbar_items_list_);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Unchecked);
            item->setData(Qt::UserRole, QString::fromLatin1(m.key));
        }
    }
}

QWidget* OptionsDialog::BuildTaskbarTab() {
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* tab = new QWidget(scroll);
    auto* vbox = new QVBoxLayout(tab);

    show_taskbar_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_SHOW_TASKBAR_WINDOW", "Show Taskbar Window")),
        tab);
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

    taskbar_display_combo_ = new QComboBox(tab);
    const auto screens = QGuiApplication::screens();
    const int num_screens = std::max(1, static_cast<int>(screens.size()));
    for (int i = 0; i < num_screens; ++i) {
        const QString lbl = (i == 0)
                                ? QString::fromStdString(
                                      lang_.GetClean("IDS_PRIMARY_DISPLAY", "Primary display"))
                                : QString("Display %1").arg(i + 1);
        taskbar_display_combo_->addItem(lbl, i);
    }
    taskbar_display_combo_->setCurrentIndex(
        std::clamp(working_config_.taskbar_display_index, 0, num_screens - 1));
    form->addRow(
        QString::fromStdString(
            lang_.GetClean("TXT_DISPLAY_TO_SHOW_TASKBAR_WND", "Display monitor:")),
        taskbar_display_combo_);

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
    taskbar_bg_btn_ = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_BACKGROUND_COLOR", "Background Color")), tab);
    UpdateColorButton(taskbar_bg_btn_, working_config_.taskbar_bg_color);
    connect(taskbar_bg_btn_, &QPushButton::clicked, this,
            [this]() { PickColor(working_config_.taskbar_bg_color, taskbar_bg_btn_); });
    taskbar_text_btn_ = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_TEXT_COLOR", "Text Color")), tab);
    UpdateColorButton(taskbar_text_btn_, working_config_.taskbar_text_color);
    connect(taskbar_text_btn_, &QPushButton::clicked, this,
            [this]() { PickColor(working_config_.taskbar_text_color, taskbar_text_btn_); });
    crow->addWidget(taskbar_bg_btn_);
    crow->addWidget(taskbar_text_btn_);
    form->addRow(QStringLiteral("Custom Colors:"), crow);

    auto* layout_row = new QHBoxLayout();
    taskbar_transparent_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_BACKGROUND_TRANSPARENT", "Background transparent")),
        tab);
    taskbar_transparent_cb_->setChecked(working_config_.taskbar_transparent);
    taskbar_horiz_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_HORIZONTAL_ARRANGE", "Horizontal arrange")),
        tab);
    taskbar_horiz_cb_->setChecked(working_config_.taskbar_horizontal_arrange);
    taskbar_right_align_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_VALUE_RIGHT_ALIGN", "Align values right")), tab);
    taskbar_right_align_cb_->setChecked(working_config_.taskbar_value_right_align);
    layout_row->addWidget(taskbar_transparent_cb_);
    layout_row->addWidget(taskbar_horiz_cb_);
    layout_row->addWidget(taskbar_right_align_cb_);
    form->addRow(layout_row);

    taskbar_spacing_spin_ = new QSpinBox(tab);
    taskbar_spacing_spin_->setRange(0, 32);
    taskbar_spacing_spin_->setValue(working_config_.taskbar_item_spacing);
    taskbar_spacing_spin_->setSuffix(QStringLiteral(" px"));
    form->addRow(QString::fromStdString(lang_.GetClean("TXT_ITEM_SPACING", "Item spacing:")),
                 taskbar_spacing_spin_);

    taskbar_dbl_click_combo_ = new QComboBox(tab);
    PopulateDoubleClickCombo(taskbar_dbl_click_combo_,
                             working_config_.taskbar_double_click_action);
    form->addRow(
        QString::fromStdString(lang_.GetClean("TXT_DOUBLE_CLICK_ACTION", "Double click action:")),
        taskbar_dbl_click_combo_);
    vbox->addLayout(form);

    // Resource & Net Speed Graphs
    auto* graph_box = new QGroupBox(
        QString::fromStdString(
            lang_.GetClean("TXT_RESOURCE_USAGE_GRAPH", "Resource usage graph")),
        tab);
    auto* ggrid = new QGridLayout(graph_box);
    taskbar_res_graph_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_SHOW_RESOURCE_USAGE_GRAPH", "Show resource usage graph")),
        graph_box);
    taskbar_res_graph_cb_->setChecked(working_config_.taskbar_show_resource_graph);
    taskbar_net_graph_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_SHOW_NET_SPEED_GRAPH", "Show net speed graph")),
        graph_box);
    taskbar_net_graph_cb_->setChecked(working_config_.taskbar_show_net_speed_graph);
    ggrid->addWidget(taskbar_res_graph_cb_, 0, 0);
    ggrid->addWidget(taskbar_net_graph_cb_, 0, 1);

    taskbar_graph_mode_combo_ = new QComboBox(graph_box);
    taskbar_graph_mode_combo_->addItem(
        QString::fromStdString(lang_.GetClean("TXT_BAR_MODE", "Bar mode")),
        static_cast<int>(GraphDisplayMode::Bar));
    taskbar_graph_mode_combo_->addItem(
        QString::fromStdString(lang_.GetClean("TXT_PLOT_MODE", "Plot mode")),
        static_cast<int>(GraphDisplayMode::Plot));
    taskbar_graph_mode_combo_->setCurrentIndex(
        working_config_.taskbar_graph_mode == GraphDisplayMode::Plot ? 1 : 0);

    taskbar_graph_color_btn_ = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_USAGE_GRAPH_COLOR", "Graph Color")), graph_box);
    UpdateColorButton(taskbar_graph_color_btn_, working_config_.taskbar_graph_color);
    connect(taskbar_graph_color_btn_, &QPushButton::clicked, this,
            [this]() { PickColor(working_config_.taskbar_graph_color, taskbar_graph_color_btn_); });
    ggrid->addWidget(taskbar_graph_mode_combo_, 1, 0);
    ggrid->addWidget(taskbar_graph_color_btn_, 1, 1);

    ggrid->addWidget(new QLabel(QStringLiteral("Net graph max:"), graph_box), 2, 0);
    taskbar_net_max_spin_ = new QSpinBox(graph_box);
    taskbar_net_max_spin_->setRange(64, 1048576);
    taskbar_net_max_spin_->setValue(
        static_cast<int>(std::min<uint64_t>(working_config_.taskbar_net_speed_graph_max_kib, 1048576)));
    taskbar_net_max_spin_->setSuffix(QStringLiteral(" KB/s"));
    ggrid->addWidget(taskbar_net_max_spin_, 2, 1);
    vbox->addWidget(graph_box);

    // Visible Items & Order (Windows Display Settings parity + Horizontal Flex Drag-and-Drop)
    auto* items_box = new QGroupBox(
        QString::fromStdString(lang_.GetClean("TXT_DISPLAY_SETTINGS", "Display Settings")), tab);
    auto* ivbox = new QVBoxLayout(items_box);

    auto* ihbox = new QHBoxLayout();
    taskbar_items_list_ = new QListWidget(items_box);
    taskbar_items_list_->setMinimumHeight(140);
    taskbar_items_list_->setDragEnabled(true);
    taskbar_items_list_->setAcceptDrops(true);
    taskbar_items_list_->setDropIndicatorShown(true);
    taskbar_items_list_->setDragDropMode(QAbstractItemView::InternalMove);
    taskbar_items_list_->setDefaultDropAction(Qt::MoveAction);
    taskbar_items_list_->setResizeMode(QListView::Adjust);
    PopulateTaskbarItemsList(working_config_.visible_items);
    ihbox->addWidget(taskbar_items_list_, 1);

    auto* ibtns = new QVBoxLayout();
    taskbar_move_prev_btn_ = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_MOVE_UP_BUTTON", "Move Up")), items_box);
    taskbar_move_next_btn_ = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_MOVE_DOWN_BUTTON", "Move Down")), items_box);
    auto* def_btn = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_RESTORE_DEFAULT_BUTTON", "Restore Default")),
        items_box);
    connect(taskbar_move_prev_btn_, &QPushButton::clicked, this, [this]() {
        const int row = taskbar_items_list_->currentRow();
        if (row > 0) {
            auto* it = taskbar_items_list_->takeItem(row);
            taskbar_items_list_->insertItem(row - 1, it);
            taskbar_items_list_->setCurrentRow(row - 1);
            UpdateTaskbarPreview();
        }
    });
    connect(taskbar_move_next_btn_, &QPushButton::clicked, this, [this]() {
        const int row = taskbar_items_list_->currentRow();
        if (row >= 0 && row + 1 < taskbar_items_list_->count()) {
            auto* it = taskbar_items_list_->takeItem(row);
            taskbar_items_list_->insertItem(row + 1, it);
            taskbar_items_list_->setCurrentRow(row + 1);
            UpdateTaskbarPreview();
        }
    });
    connect(def_btn, &QPushButton::clicked, this, [this]() {
        PopulateTaskbarItemsList({"up", "down", "cpu", "memory"});
        UpdateTaskbarPreview();
    });
    ibtns->addWidget(taskbar_move_prev_btn_);
    ibtns->addWidget(taskbar_move_next_btn_);
    ibtns->addWidget(def_btn);
    ibtns->addStretch();
    ihbox->addLayout(ibtns);
    ivbox->addLayout(ihbox);

    taskbar_preview_label_ = new QLabel(items_box);
    taskbar_preview_label_->setTextFormat(Qt::PlainText);
    taskbar_preview_label_->setAlignment(Qt::AlignCenter);
    taskbar_preview_label_->setMinimumHeight(40);
    taskbar_preview_label_->setStyleSheet(
        QStringLiteral("background-color: #1e2430; color: #ebf0f8; border: 1px solid #3c4658; "
                       "border-radius: 4px; padding: 4px 8px; font-family: monospace;"));
    ivbox->addWidget(taskbar_preview_label_);
    vbox->addWidget(items_box);

    connect(taskbar_horiz_cb_, &QCheckBox::toggled, this, [this](bool) {
        SyncTaskbarListFlow();
        UpdateTaskbarPreview();
    });
    connect(taskbar_right_align_cb_, &QCheckBox::toggled, this,
            [this](bool) { UpdateTaskbarPreview(); });
    connect(taskbar_spacing_spin_, qOverload<int>(&QSpinBox::valueChanged), this,
            [this](int) { UpdateTaskbarPreview(); });
    connect(taskbar_items_list_, &QListWidget::itemChanged, this,
            [this](QListWidgetItem*) { UpdateTaskbarPreview(); });
    connect(taskbar_items_list_->model(), &QAbstractItemModel::rowsMoved, this,
            [this]() { UpdateTaskbarPreview(); });

    SyncTaskbarListFlow();
    UpdateTaskbarPreview();

    scroll->setWidget(tab);
    return scroll;
}

void OptionsDialog::SyncTaskbarListFlow() {
    if (!taskbar_items_list_ || !taskbar_horiz_cb_) {
        return;
    }
    const bool horiz = taskbar_horiz_cb_->isChecked();
    if (horiz) {
        taskbar_items_list_->setFlow(QListView::LeftToRight);
        taskbar_items_list_->setWrapping(true);
        taskbar_items_list_->setSpacing(4);
        taskbar_items_list_->setMovement(QListView::Snap);
        if (taskbar_move_prev_btn_) {
            taskbar_move_prev_btn_->setText(QStringLiteral("Move Left"));
        }
        if (taskbar_move_next_btn_) {
            taskbar_move_next_btn_->setText(QStringLiteral("Move Right"));
        }
    } else {
        taskbar_items_list_->setFlow(QListView::TopToBottom);
        taskbar_items_list_->setWrapping(false);
        taskbar_items_list_->setSpacing(1);
        if (taskbar_move_prev_btn_) {
            taskbar_move_prev_btn_->setText(
                QString::fromStdString(lang_.GetClean("TXT_MOVE_UP_BUTTON", "Move Up")));
        }
        if (taskbar_move_next_btn_) {
            taskbar_move_next_btn_->setText(
                QString::fromStdString(lang_.GetClean("TXT_MOVE_DOWN_BUTTON", "Move Down")));
        }
    }
}

void OptionsDialog::UpdateTaskbarPreview() {
    if (!taskbar_preview_label_ || !taskbar_items_list_) {
        return;
    }
    auto sample_for = [](const std::string& key) -> std::pair<QString, QString> {
        if (key == "up") return {QStringLiteral("↑"), QStringLiteral("128.5 KB/s")};
        if (key == "down") return {QStringLiteral("↓"), QStringLiteral("1.42 MB/s")};
        if (key == "total_speed") return {QStringLiteral("↑↓"), QStringLiteral("1.55 MB/s")};
        if (key == "cpu") return {QStringLiteral("CPU"), QStringLiteral("24%")};
        if (key == "memory") return {QStringLiteral("MEM"), QStringLiteral("56%")};
        if (key == "gpu_usage") return {QStringLiteral("GPU"), QStringLiteral("18%")};
        if (key == "hdd_usage") return {QStringLiteral("HDD"), QStringLiteral("4%")};
        if (key == "cpu_temperature") return {QStringLiteral("CPU"), QStringLiteral("52°C")};
        if (key == "gpu_temperature") return {QStringLiteral("GPU"), QStringLiteral("48°C")};
        if (key == "hdd_temperature") return {QStringLiteral("HDD"), QStringLiteral("38°C")};
        if (key == "main_board_temperature") return {QStringLiteral("MBD"), QStringLiteral("40°C")};
        if (key == "cpu_freq") return {QStringLiteral("Freq"), QStringLiteral("3.60 GHz")};
        if (key == "today_traffic") return {QStringLiteral("Today"), QStringLiteral("28.4 MB")};
        return {QString::fromStdString(key), QStringLiteral("--")};
    };

    std::vector<std::pair<QString, QString>> items;
    for (int i = 0; i < taskbar_items_list_->count(); ++i) {
        const auto* it = taskbar_items_list_->item(i);
        if (it->checkState() == Qt::Checked) {
            items.push_back(sample_for(it->data(Qt::UserRole).toString().toStdString()));
        }
    }
    if (items.empty()) {
        taskbar_preview_label_->setText(QStringLiteral("(Select at least one item)"));
        return;
    }

    const int spacing_px = taskbar_spacing_spin_ ? taskbar_spacing_spin_->value() : 6;
    const QString sep(std::max(1, (spacing_px + 2) / 3), QLatin1Char(' '));
    const bool horiz = taskbar_horiz_cb_ && taskbar_horiz_cb_->isChecked();
    if (horiz) {
        QStringList parts;
        for (const auto& [lbl, val] : items) {
            parts << (lbl + " " + val);
        }
        taskbar_preview_label_->setText(parts.join(sep));
    } else {
        const std::size_t cols = (items.size() + 1) / 2;
        QStringList r0;
        QStringList r1;
        for (std::size_t c = 0; c < cols; ++c) {
            const std::size_t i0 = c * 2;
            const std::size_t i1 = i0 + 1;
            const QString s0 = items[i0].first + " " + items[i0].second;
            const QString s1 =
                (i1 < items.size()) ? (items[i1].first + " " + items[i1].second) : QString();
            const int w = std::max(static_cast<int>(s0.size()), static_cast<int>(s1.size()));
            r0 << s0.leftJustified(w, QLatin1Char(' '));
            r1 << s1.leftJustified(w, QLatin1Char(' '));
        }
        taskbar_preview_label_->setText(r0.join(sep) + QLatin1Char('\n') + r1.join(sep));
    }
}

QWidget* OptionsDialog::BuildGeneralTab(bool autostart_enabled,
                                        const std::vector<std::string>& interfaces,
                                        const std::vector<std::string>& language_files) {
    auto* tab = new QWidget(this);
    auto* form = new QFormLayout(tab);

    autostart_cb_ = new QCheckBox(
        QString::fromStdString(
            lang_.GetClean("TXT_AUTO_RUN_CHECK", "Auto run on login")),
        tab);
    autostart_cb_->setChecked(autostart_enabled);
    form->addRow(QString::fromStdString(lang_.GetClean("TXT_AUTO_RUN", "Auto run")) + ":",
                 autostart_cb_);

    auto* upd_row = new QHBoxLayout();
    check_updates_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_CHECK_UPDATE", "Check for update at startup")),
        tab);
    check_updates_cb_->setChecked(working_config_.check_updates_on_startup);
    auto* check_now_btn = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_CHECK_NOW", "Check now")), tab);
    connect(check_now_btn, &QPushButton::clicked, this, &OptionsDialog::checkUpdateRequested);
    upd_row->addWidget(check_updates_cb_, 1);
    upd_row->addWidget(check_now_btn);
    form->addRow(QStringLiteral("Updates:"), upd_row);

    lang_combo_ = new QComboBox(tab);
    lang_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_FOLLOWING_SYSTEM", "Following system")),
        QStringLiteral("auto"));
    for (const auto& f : language_files) {
        lang_combo_->addItem(QString::fromStdString(f), QString::fromStdString(f));
    }
    const int lang_idx =
        lang_combo_->findData(QString::fromStdString(working_config_.language_file));
    if (lang_idx >= 0) {
        lang_combo_->setCurrentIndex(lang_idx);
    }
    form->addRow(QString::fromStdString(lang_.GetClean("TXT_LANGUAGE", "Language:")), lang_combo_);

    iface_combo_ = new QComboBox(tab);
    iface_combo_->addItem(
        QString::fromStdString(lang_.GetClean("TXT_AUTO_SELECT", "Auto Select")), QStringLiteral(""));
    for (const auto& iface : interfaces) {
        iface_combo_->addItem(QString::fromStdString(iface), QString::fromStdString(iface));
    }
    const int iface_idx =
        iface_combo_->findData(QString::fromStdString(working_config_.interface_name));
    if (iface_idx >= 0) {
        iface_combo_->setCurrentIndex(iface_idx);
    }
    form->addRow(QStringLiteral("Network Interface:"), iface_combo_);

    auto* int_row = new QHBoxLayout();
    interval_spin_ = new QSpinBox(tab);
    interval_spin_->setRange(200, 5000);
    interval_spin_->setSingleStep(100);
    interval_spin_->setValue(working_config_.monitoring_interval_ms);
    interval_spin_->setSuffix(
        " " + QString::fromStdString(lang_.GetClean("TXT_MILLISECONDS", "ms")));
    auto* int_def_btn = new QPushButton(
        QString::fromStdString(
            lang_.GetClean("TXT_RESTORE_DEFAULT_TIME_SPAN_BUTTON", "Restore default")),
        tab);
    connect(int_def_btn, &QPushButton::clicked, this, [this]() { interval_spin_->setValue(1000); });
    int_row->addWidget(interval_spin_, 1);
    int_row->addWidget(int_def_btn);
    form->addRow(
        QString::fromStdString(lang_.GetClean("TXT_MONITORING_INTERVALS", "Monitoring intervals:")),
        int_row);

    show_notify_icon_cb_ = new QCheckBox(
        QString::fromStdString(lang_.GetClean("TXT_SHOW_NOTIFY_ICON_CHECK", "Show Notify Icon")),
        tab);
    show_notify_icon_cb_->setChecked(working_config_.show_notify_icon);
    form->addRow(QString::fromStdString(lang_.GetClean("TXT_DISPLAY", "Display")) + ":",
                 show_notify_icon_cb_);

    if (!config_dir_.empty()) {
        auto* open_cfg_btn = new QPushButton(
            QString::fromStdString(
                lang_.GetClean("TXT_OPEN_CONFIG_PATH_BUTTON", "Open configuration file directory")),
            tab);
        connect(open_cfg_btn, &QPushButton::clicked, this, [this]() {
            QDesktopServices::openUrl(
                QUrl::fromLocalFile(QString::fromStdString(config_dir_.string())));
        });
        form->addRow(open_cfg_btn);
    }

    return tab;
}

QWidget* OptionsDialog::BuildAlertsHotkeysTab() {
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* container = new QWidget(scroll);
    auto* vbox = new QVBoxLayout(container);

    auto* alerts_box = new QGroupBox(
        QString::fromStdString(lang_.GetClean("TXT_NOTIFICATION_MESSAGE", "Notification Message")),
        container);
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

    add_rule(0,
             QString::fromStdString(lang_.GetClean("TXT_TODAY_TRAFFIC_TIP_CHECK",
                                                   "Notify when today traffic reached")),
             working_config_.alert_daily_traffic_enabled,
             static_cast<int>(std::min<uint64_t>(working_config_.alert_daily_traffic_mib, 1048576)),
             1, 1048576, QStringLiteral(" MiB"), alert_traffic_cb_, alert_traffic_spin_);
    add_rule(1,
             QString::fromStdString(lang_.GetClean("TXT_CPU_TEMP_TIP_CHECK", "CPU temperature")),
             working_config_.alert_cpu_temp_enabled, working_config_.alert_cpu_temp_c, 30, 120,
             QStringLiteral(" °C"), alert_cpu_temp_cb_, alert_cpu_temp_spin_);
    add_rule(2,
             QString::fromStdString(lang_.GetClean("TXT_GPU_TEMP_TIP_CHECK", "GPU temperature")),
             working_config_.alert_gpu_temp_enabled, working_config_.alert_gpu_temp_c, 30, 120,
             QStringLiteral(" °C"), alert_gpu_temp_cb_, alert_gpu_temp_spin_);
    add_rule(3,
             QString::fromStdString(lang_.GetClean("TXT_HDD_TEMP_TIP_CHECK", "HDD temperature")),
             working_config_.alert_hdd_temp_enabled, working_config_.alert_hdd_temp_c, 30, 100,
             QStringLiteral(" °C"), alert_hdd_temp_cb_, alert_hdd_temp_spin_);
    add_rule(
        4,
        QString::fromStdString(lang_.GetClean("TXT_MBD_TEMP_TIP_CHECK", "Mainboard temperature")),
        working_config_.alert_mainboard_temp_enabled, working_config_.alert_mainboard_temp_c, 30,
        110, QStringLiteral(" °C"), alert_mb_temp_cb_, alert_mb_temp_spin_);
    add_rule(5, QStringLiteral("CPU usage"), working_config_.alert_cpu_usage_enabled,
             working_config_.alert_cpu_usage_pct, 10, 100, QStringLiteral(" %"),
             alert_cpu_usage_cb_, alert_cpu_usage_spin_);
    add_rule(6,
             QString::fromStdString(lang_.GetClean("TXT_MEMORY_USAGE_TIP_CHECK", "Memory usage")),
             working_config_.alert_mem_usage_enabled, working_config_.alert_mem_usage_pct, 10, 100,
             QStringLiteral(" %"), alert_mem_usage_cb_, alert_mem_usage_spin_);

    agrid->addWidget(new QLabel(QStringLiteral("Alert cooldown:"), alerts_box), 7, 0);
    alert_cooldown_spin_ = new QSpinBox(alerts_box);
    alert_cooldown_spin_->setRange(10, 86400);
    alert_cooldown_spin_->setValue(working_config_.alert_cooldown_seconds);
    alert_cooldown_spin_->setSuffix(QStringLiteral(" s"));
    agrid->addWidget(alert_cooldown_spin_, 7, 1);
    vbox->addWidget(alerts_box);

    auto* hk_box = new QGroupBox(QStringLiteral("Global Hotkeys"), container);
    auto* hform = new QFormLayout(hk_box);
    auto make_hk = [&](const std::string& seq) {
        auto* edit = new QKeySequenceEdit(QKeySequence(QString::fromStdString(seq)), hk_box);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        edit->setMaximumSequenceLength(1);
#else
        QObject::connect(edit, &QKeySequenceEdit::keySequenceChanged, edit,
                         [edit](const QKeySequence& ks) {
                             if (ks.count() > 1) {
                                 edit->setKeySequence(QKeySequence(ks[0]));
                             }
                         });
#endif
        return edit;
    };
    hk_toggle_floating_ = make_hk(working_config_.hotkey_toggle_floating);
    hk_toggle_taskbar_ = make_hk(working_config_.hotkey_toggle_taskbar);
    hk_toggle_mouse_through_ = make_hk(working_config_.hotkey_toggle_mouse_through);
    hk_toggle_lock_pos_ = make_hk(working_config_.hotkey_toggle_lock_position);
    hk_open_options_ = make_hk(working_config_.hotkey_open_options);
    hk_open_history_ = make_hk(working_config_.hotkey_open_history);

    hform->addRow(QStringLiteral("Toggle Main Window:"), hk_toggle_floating_);
    hform->addRow(QStringLiteral("Toggle Taskbar Window:"), hk_toggle_taskbar_);
    hform->addRow(QStringLiteral("Toggle Mouse Penetrate:"), hk_toggle_mouse_through_);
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

    auto* btn_row = new QHBoxLayout();
    plugin_opts_btn_ = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_OPTINS_BUTTON", "Options...")), tab);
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
    btn_row->addWidget(plugin_opts_btn_);

    if (!user_plugins_dir_.empty()) {
        auto* open_pdir = new QPushButton(
            QString::fromStdString(
                lang_.GetClean("TXT_OPEN_PLUGIN_DIR_STATIC", "Open plugin directory")),
            tab);
        connect(open_pdir, &QPushButton::clicked, this, [this]() {
            std::error_code ec;
            std::filesystem::create_directories(user_plugins_dir_, ec);
            QDesktopServices::openUrl(
                QUrl::fromLocalFile(QString::fromStdString(user_plugins_dir_.string())));
        });
        btn_row->addWidget(open_pdir);
    }
    btn_row->addStretch();
    vbox->addLayout(btn_row);
    return tab;
}

void OptionsDialog::UpdateColorButton(QPushButton* btn, const RgbColor& color) {
    const QString hex = QString::fromStdString(RgbToHex(color));
    const int luma = (color.r * 299 + color.g * 587 + color.b * 114) / 1000;
    const QString fg = (luma > 128) ? QStringLiteral("#000000") : QStringLiteral("#ffffff");
    btn->setStyleSheet(QString("background-color: %1; color: %2;").arg(hex, fg));
}

void OptionsDialog::PickColor(RgbColor& target, QPushButton* btn) {
    const QColor chosen = QColorDialog::getColor(QColor(target.r, target.g, target.b), this,
                                                 QStringLiteral("Pick Color"));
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
    cfg.monitoring_interval_ms = interval_spin_->value();
    cfg.show_notify_icon = show_notify_icon_cb_->isChecked();
    if (lang_combo_->currentIndex() >= 0) {
        cfg.language_file = lang_combo_->currentData().toString().toStdString();
    }
    if (iface_combo_->currentIndex() >= 0) {
        cfg.interface_name = iface_combo_->currentData().toString().toStdString();
    }
    cfg.unit_mode = static_cast<SpeedUnitMode>(unit_mode_combo_->currentData().toInt());
    cfg.short_unit = short_unit_cb_->isChecked();
    cfg.hide_unit = hide_unit_cb_->isChecked();
    cfg.hide_percent = hide_percent_cb_->isChecked();
    cfg.separate_value_unit_with_space = separate_space_cb_->isChecked();
    cfg.swap_up_down = swap_up_down_cb_->isChecked();
    cfg.memory_display_mode =
        static_cast<MemoryDisplayMode>(mem_display_combo_->currentData().toInt());

    cfg.opacity = static_cast<double>(opacity_slider_->value()) / 100.0;
    cfg.always_on_top = always_on_top_cb_->isChecked();
    cfg.lock_position = lock_position_cb_->isChecked();
    cfg.mouse_through = mouse_through_cb_->isChecked();
    cfg.snap_to_edges = snap_to_edges_cb_->isChecked();
    cfg.allow_out_of_border = allow_out_of_border_cb_->isChecked();
    cfg.hide_when_fullscreen = hide_fullscreen_cb_->isChecked();
    cfg.show_tool_tip = show_tooltip_cb_->isChecked();
    cfg.double_click_action =
        static_cast<DoubleClickAction>(double_click_combo_->currentData().toInt());
    cfg.use_custom_font = custom_font_cb_->isChecked();
    cfg.font_family = font_combo_->currentFont().family().toStdString();
    cfg.font_size = font_size_spin_->value();
    cfg.use_custom_colors = custom_colors_cb_->isChecked();

    cfg.show_taskbar_window = show_taskbar_cb_->isChecked();
    cfg.taskbar_position = static_cast<TaskbarPosition>(taskbar_pos_combo_->currentData().toInt());
    cfg.taskbar_display_index = taskbar_display_combo_->currentData().toInt();
    cfg.taskbar_theme = static_cast<TaskbarTheme>(taskbar_theme_combo_->currentData().toInt());
    cfg.taskbar_transparent = taskbar_transparent_cb_->isChecked();
    cfg.taskbar_horizontal_arrange = taskbar_horiz_cb_->isChecked();
    cfg.taskbar_value_right_align = taskbar_right_align_cb_->isChecked();
    cfg.taskbar_item_spacing = taskbar_spacing_spin_->value();
    cfg.taskbar_show_resource_graph = taskbar_res_graph_cb_->isChecked();
    cfg.taskbar_show_net_speed_graph = taskbar_net_graph_cb_->isChecked();
    cfg.taskbar_graph_mode =
        static_cast<GraphDisplayMode>(taskbar_graph_mode_combo_->currentData().toInt());
    cfg.taskbar_net_speed_graph_max_kib = static_cast<uint64_t>(taskbar_net_max_spin_->value());
    cfg.taskbar_double_click_action =
        static_cast<DoubleClickAction>(taskbar_dbl_click_combo_->currentData().toInt());

    cfg.visible_items.clear();
    for (int i = 0; i < taskbar_items_list_->count(); ++i) {
        const auto* item = taskbar_items_list_->item(i);
        if (item->checkState() == Qt::Checked) {
            cfg.visible_items.push_back(item->data(Qt::UserRole).toString().toStdString());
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
