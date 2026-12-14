#pragma once

#include "core/app_config.h"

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
                  QWidget* parent = nullptr);

    AppConfig ResultConfig() const;
    bool AutostartEnabled() const;

signals:
    void opacityPreviewChanged(double opacity);
    void pluginOptionsRequested(const std::string& plugin_id);

private:
    QWidget* BuildGeneralTab(bool autostart_enabled,
                             const std::vector<std::string>& interfaces,
                             const std::vector<std::string>& language_files);
    QWidget* BuildFloatingTab();
    QWidget* BuildTaskbarTab();
    QWidget* BuildAlertsHotkeysTab();
    QWidget* BuildPluginsTab(const std::vector<PluginOptionEntry>& plugins);

    void UpdateColorButton(QPushButton* btn, const RgbColor& color);
    void PickColor(RgbColor& target, QPushButton* btn);

    AppConfig working_config_;

    // General
    QCheckBox* autostart_cb_ = nullptr;
    QComboBox* lang_combo_ = nullptr;
    QComboBox* iface_combo_ = nullptr;
    QCheckBox* check_updates_cb_ = nullptr;
    QComboBox* unit_mode_combo_ = nullptr;
    QCheckBox* short_unit_cb_ = nullptr;
    QCheckBox* swap_up_down_cb_ = nullptr;

    // Floating window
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
    QCheckBox* hide_fullscreen_cb_ = nullptr;

    // Taskbar / Panel
    QCheckBox* show_taskbar_cb_ = nullptr;
    QComboBox* taskbar_pos_combo_ = nullptr;
    QComboBox* taskbar_theme_combo_ = nullptr;
    QPushButton* taskbar_bg_btn_ = nullptr;
    QPushButton* taskbar_text_btn_ = nullptr;
    std::map<std::string, QCheckBox*> taskbar_item_cbs_;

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
