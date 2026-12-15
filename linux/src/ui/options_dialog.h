#pragma once

#include "core/app_config.h"
#include "core/lang_loader.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFontComboBox>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>

#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <map>
#include <string>
#include <vector>

namespace tm_linux {

struct PluginOptionEntry {
    std::string id;
    std::string name;
    std::string description;
    bool enabled = true;
    bool has_options = false;
};

class OptionsDialog : public QDialog {
    Q_OBJECT

public:
    OptionsDialog(const AppConfig& initial_config,
                  bool autostart_enabled,
                  const std::vector<std::string>& interfaces,
                  const std::vector<std::string>& language_files,
                  const std::vector<PluginOptionEntry>& plugins,
                  const LanguagePack& lang = {},
                  const std::filesystem::path& config_dir = {},
                  const std::filesystem::path& user_plugins_dir = {},
                  int initial_tab = 0,
                  QWidget* parent = nullptr);

    AppConfig ResultConfig() const;
    bool AutostartEnabled() const;

signals:
    void opacityPreviewChanged(double opacity);
    void pluginOptionsRequested(const std::string& plugin_id);
    void checkUpdateRequested();
    void applyRequested(const AppConfig& config, bool autostart_enabled);

private:
    QWidget* BuildMainWindowTab();
    QWidget* BuildTaskbarTab();
    QWidget* BuildGeneralTab(bool autostart_enabled,
                             const std::vector<std::string>& interfaces,
                             const std::vector<std::string>& language_files);
    QWidget* BuildAlertsHotkeysTab();
    QWidget* BuildPluginsTab(const std::vector<PluginOptionEntry>& plugins);

    void PopulateDoubleClickCombo(QComboBox* combo, DoubleClickAction current) const;
    void PopulateTaskbarItemsList(const std::vector<std::string>& visible_items);
    void SyncTaskbarListFlow();
    void UpdateTaskbarPreview();
    void OpenDisplayTextDialog();
    void UpdateColorButton(QPushButton* btn, const RgbColor& color);
    void PickColor(RgbColor& target, QPushButton* btn);

    AppConfig working_config_;
    LanguagePack lang_;
    std::filesystem::path config_dir_;
    std::filesystem::path user_plugins_dir_;
    QTabWidget* tabs_ = nullptr;

    // General
    QCheckBox* autostart_cb_ = nullptr;
    QComboBox* lang_combo_ = nullptr;
    QComboBox* iface_combo_ = nullptr;
    QCheckBox* check_updates_cb_ = nullptr;
    QSpinBox* interval_spin_ = nullptr;
    QCheckBox* show_notify_icon_cb_ = nullptr;

    // Main / Floating window
    QSlider* opacity_slider_ = nullptr;
    QLabel* opacity_label_ = nullptr;
    QCheckBox* custom_font_cb_ = nullptr;
    QFontComboBox* font_combo_ = nullptr;
    QSpinBox* font_size_spin_ = nullptr;
    QCheckBox* custom_colors_cb_ = nullptr;
    QPushButton* bg_color_btn_ = nullptr;
    std::map<DisplayItem, QPushButton*> item_color_btns_;
    QCheckBox* always_on_top_cb_ = nullptr;
    QCheckBox* lock_position_cb_ = nullptr;
    QCheckBox* mouse_through_cb_ = nullptr;
    QCheckBox* snap_to_edges_cb_ = nullptr;
    QCheckBox* allow_out_of_border_cb_ = nullptr;
    QCheckBox* hide_fullscreen_cb_ = nullptr;
    QCheckBox* show_tooltip_cb_ = nullptr;
    QComboBox* double_click_combo_ = nullptr;
    QComboBox* unit_mode_combo_ = nullptr;
    QCheckBox* short_unit_cb_ = nullptr;
    QCheckBox* hide_unit_cb_ = nullptr;
    QCheckBox* hide_percent_cb_ = nullptr;
    QCheckBox* separate_space_cb_ = nullptr;
    QCheckBox* swap_up_down_cb_ = nullptr;
    QComboBox* mem_display_combo_ = nullptr;

    // Taskbar / Panel
    QCheckBox* show_taskbar_cb_ = nullptr;
    QComboBox* taskbar_pos_combo_ = nullptr;
    QComboBox* taskbar_display_combo_ = nullptr;
    QComboBox* taskbar_theme_combo_ = nullptr;
    QCheckBox* taskbar_transparent_cb_ = nullptr;
    QCheckBox* taskbar_horiz_cb_ = nullptr;
    QCheckBox* taskbar_right_align_cb_ = nullptr;
    QSpinBox* taskbar_spacing_spin_ = nullptr;
    QCheckBox* taskbar_res_graph_cb_ = nullptr;
    QCheckBox* taskbar_net_graph_cb_ = nullptr;
    QComboBox* taskbar_graph_mode_combo_ = nullptr;
    QSpinBox* taskbar_net_max_spin_ = nullptr;
    QPushButton* taskbar_graph_color_btn_ = nullptr;
    QComboBox* taskbar_dbl_click_combo_ = nullptr;
    QPushButton* taskbar_bg_btn_ = nullptr;
    QPushButton* taskbar_text_btn_ = nullptr;
    QListWidget* taskbar_items_list_ = nullptr;
    QPushButton* taskbar_move_prev_btn_ = nullptr;
    QPushButton* taskbar_move_next_btn_ = nullptr;
    QLabel* taskbar_preview_label_ = nullptr;

    // Alerts
    QCheckBox* alert_traffic_cb_ = nullptr;
    QSpinBox* alert_traffic_spin_ = nullptr;
    QCheckBox* alert_cpu_temp_cb_ = nullptr;
    QSpinBox* alert_cpu_temp_spin_ = nullptr;
    QCheckBox* alert_gpu_temp_cb_ = nullptr;
    QSpinBox* alert_gpu_temp_spin_ = nullptr;
    QCheckBox* alert_hdd_temp_cb_ = nullptr;
    QSpinBox* alert_hdd_temp_spin_ = nullptr;
    QCheckBox* alert_mb_temp_cb_ = nullptr;
    QSpinBox* alert_mb_temp_spin_ = nullptr;
    QCheckBox* alert_cpu_usage_cb_ = nullptr;
    QSpinBox* alert_cpu_usage_spin_ = nullptr;
    QCheckBox* alert_mem_usage_cb_ = nullptr;
    QSpinBox* alert_mem_usage_spin_ = nullptr;
    QSpinBox* alert_cooldown_spin_ = nullptr;

    // Hotkeys
    QKeySequenceEdit* hk_toggle_floating_ = nullptr;
    QKeySequenceEdit* hk_toggle_taskbar_ = nullptr;
    QKeySequenceEdit* hk_toggle_mouse_through_ = nullptr;
    QKeySequenceEdit* hk_toggle_lock_pos_ = nullptr;
    QKeySequenceEdit* hk_open_options_ = nullptr;
    QKeySequenceEdit* hk_open_history_ = nullptr;

    // Plugins
    QListWidget* plugin_list_ = nullptr;
    QPushButton* plugin_opts_btn_ = nullptr;
    std::vector<PluginOptionEntry> plugins_;
};

}  // namespace tm_linux
