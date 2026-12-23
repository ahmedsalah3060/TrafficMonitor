#pragma once

#include "core/skin_loader.h"

#include <cstdint>
#ifndef Q_MOC_RUN
#include <filesystem>
#endif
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

enum class DoubleClickAction : int {
    OpenConnectionDetails = 0,
    OpenHistory = 1,
    ShowMoreInfo = 2,
    OpenOptions = 3,
    OpenTaskManager = 4,
    ChangeSkin = 5,
    None = 6,
};

enum class MemoryDisplayMode : int {
    UsagePercent = 0,
    Used = 1,
    Available = 2,
};

enum class GraphDisplayMode : int {
    Bar = 0,
    Plot = 1,
};

struct AppConfig {
    // General
    std::string interface_name;
    std::string skin_name = "0_default";
    std::string language_file = "auto";
    bool check_updates_on_startup = false;
    int monitoring_interval_ms = 1000;
    bool show_notify_icon = true;
    int notify_icon_style = 0;

    // Floating window appearance & behavior
    bool show_floating_window = true;
    bool show_more_info = true;
    bool use_custom_font = false;
    std::string font_family;
    int font_size = 10;
    bool use_custom_colors = false;
    RgbColor bg_color{24, 28, 36};
    std::map<DisplayItem, RgbColor> text_colors;
    std::map<DisplayItem, std::string> display_text;
    double opacity = 1.0;
    SpeedUnitMode unit_mode = SpeedUnitMode::AutoBytes;
    bool swap_up_down = false;
    bool short_unit = false;
    bool hide_unit = false;
    bool hide_percent = false;
    bool separate_value_unit_with_space = true;
    MemoryDisplayMode memory_display_mode = MemoryDisplayMode::UsagePercent;
    bool always_on_top = true;
    bool lock_position = false;
    bool mouse_through = false;
    bool snap_to_edges = true;
    bool allow_out_of_border = false;
    bool hide_when_fullscreen = true;
    bool show_tool_tip = true;
    DoubleClickAction double_click_action = DoubleClickAction::ShowMoreInfo;
    bool has_window_pos = false;
    int window_x = 0;
    int window_y = 0;

    // Taskbar / Panel
    bool show_taskbar_window = true;
    TaskbarPosition taskbar_position = TaskbarPosition::Top;
    TaskbarTheme taskbar_theme = TaskbarTheme::Auto;
    RgbColor taskbar_bg_color{24, 28, 36};
    RgbColor taskbar_text_color{235, 240, 248};
    int taskbar_x_offset = 100;
    bool taskbar_horizontal_arrange = false;
    bool taskbar_transparent = false;
    bool taskbar_show_resource_graph = true;
    bool taskbar_show_net_speed_graph = false;
    uint64_t taskbar_net_speed_graph_max_kib = 10240;
    GraphDisplayMode taskbar_graph_mode = GraphDisplayMode::Bar;
    RgbColor taskbar_graph_color{64, 158, 255};
    int taskbar_item_spacing = 6;
    bool taskbar_value_right_align = true;
    int taskbar_display_index = 0;
    DoubleClickAction taskbar_double_click_action = DoubleClickAction::OpenConnectionDetails;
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

const char* DoubleClickActionToString(DoubleClickAction action);
DoubleClickAction ParseDoubleClickAction(const std::string& s);

const char* MemoryDisplayModeToString(MemoryDisplayMode mode);
MemoryDisplayMode ParseMemoryDisplayMode(const std::string& s);

const char* GraphDisplayModeToString(GraphDisplayMode mode);
GraphDisplayMode ParseGraphDisplayMode(const std::string& s);

}  // namespace tm_linux
