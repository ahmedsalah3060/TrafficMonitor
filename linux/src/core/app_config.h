#pragma once

#include "core/skin_loader.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace tm_linux {

enum class SpeedUnitMode : int {
    AutoBytes = 0,
    AutoBits = 1,
    FixedKB = 2,
    FixedMB = 3,
    FixedKb = 4,
    FixedMb = 5,
};

enum class TaskbarPosition : int {
    Top = 0,
    Bottom = 1,
};

enum class TaskbarTheme : int {
    Auto = 0,
    Dark = 1,
    Light = 2,
    Custom = 3,
};

struct AppConfig {
    // General
    std::string interface_name;
    std::string skin_name = "0默认皮肤";
    std::string language_file = "English.ini";
    bool check_updates_on_startup = false;

    // Floating window appearance & behavior
    bool show_floating_window = true;
    bool show_more_info = true;
    bool use_custom_font = false;
    std::string font_family;
    int font_size = 10;
    bool use_custom_colors = false;
    RgbColor bg_color{24, 28, 36};
    std::map<DisplayItem, RgbColor> text_colors;
    double opacity = 1.0;
    SpeedUnitMode unit_mode = SpeedUnitMode::AutoBytes;
    bool swap_up_down = false;
    bool short_unit = false;
    bool always_on_top = true;
    bool lock_position = false;
    bool mouse_through = false;
    bool snap_to_edges = true;
    bool hide_when_fullscreen = true;
    bool has_window_pos = false;
    int window_x = 0;
    int window_y = 0;

    // Taskbar / Panel
    bool show_taskbar_window = false;
    TaskbarPosition taskbar_position = TaskbarPosition::Top;
    TaskbarTheme taskbar_theme = TaskbarTheme::Auto;
    RgbColor taskbar_bg_color{24, 28, 36};
    RgbColor taskbar_text_color{235, 240, 248};
    int taskbar_x_offset = 100;
    std::vector<std::string> visible_items = {"up", "down", "cpu", "memory"};

    // Alerts
    bool alert_daily_traffic_enabled = false;
    uint64_t alert_daily_traffic_mib = 1024;
    bool alert_cpu_temp_enabled = false;
    int alert_cpu_temp_c = 85;
    bool alert_gpu_temp_enabled = false;
    int alert_gpu_temp_c = 85;
    bool alert_hdd_temp_enabled = false;
    int alert_hdd_temp_c = 60;
    bool alert_mainboard_temp_enabled = false;
    int alert_mainboard_temp_c = 75;
    bool alert_cpu_usage_enabled = false;
    int alert_cpu_usage_pct = 90;
    bool alert_mem_usage_enabled = false;
    int alert_mem_usage_pct = 90;
    int alert_cooldown_seconds = 300;

    // Global hotkeys (Qt QKeySequence portable strings, e.g. "Ctrl+Alt+T")
    std::string hotkey_toggle_floating;
    std::string hotkey_toggle_taskbar;
    std::string hotkey_toggle_mouse_through;
    std::string hotkey_toggle_lock_position;
    std::string hotkey_open_options;
    std::string hotkey_open_history;

    // Plugins
    std::vector<std::string> disabled_plugins;

    void Clamp();
    std::string Serialize() const;
    bool Parse(const std::string& content);
    bool LoadFromFile(const std::filesystem::path& path);
    bool SaveToFile(const std::filesystem::path& path) const;

    bool IsPluginDisabled(const std::string& plugin_id) const;
    void SetPluginDisabled(const std::string& plugin_id, bool disabled);
};

std::string RgbToHex(const RgbColor& color);
bool ParseHexRgb(const std::string& hex, RgbColor& out_color);

const char* SpeedUnitModeToString(SpeedUnitMode mode);
SpeedUnitMode ParseSpeedUnitMode(const std::string& s);

const char* TaskbarPositionToString(TaskbarPosition pos);
TaskbarPosition ParseTaskbarPosition(const std::string& s);

const char* TaskbarThemeToString(TaskbarTheme theme);
TaskbarTheme ParseTaskbarTheme(const std::string& s);

}  // namespace tm_linux
