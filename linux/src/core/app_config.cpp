#include "core/app_config.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace tm_linux {

namespace {

std::string Trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string ToLower(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

bool ParseBool(const std::string& v, bool fallback) {
    const std::string low = ToLower(Trim(v));
    if (low == "true" || low == "1" || low == "yes" || low == "on") {
        return true;
    }
    if (low == "false" || low == "0" || low == "no" || low == "off") {
        return false;
    }
    return fallback;
}

int ParseInt(const std::string& v, int fallback) {
    try {
        std::size_t pos = 0;
        const int val = std::stoi(Trim(v), &pos);
        return (pos > 0) ? val : fallback;
    } catch (...) {
        return fallback;
    }
}

uint64_t ParseUint64(const std::string& v, uint64_t fallback) {
    try {
        std::size_t pos = 0;
        const unsigned long long val = std::stoull(Trim(v), &pos);
        return (pos > 0) ? static_cast<uint64_t>(val) : fallback;
    } catch (...) {
        return fallback;
    }
}

double ParseDouble(const std::string& v, double fallback) {
    try {
        std::size_t pos = 0;
        const double val = std::stod(Trim(v), &pos);
        return (pos > 0) ? val : fallback;
    } catch (...) {
        return fallback;
    }
}

std::string JoinComma(const std::vector<std::string>& items) {
    std::ostringstream oss;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            oss << ',';
        }
        oss << items[i];
    }
    return oss.str();
}

std::vector<std::string> SplitComma(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string token;
    while (std::getline(ss, token, ',')) {
        const std::string t = Trim(token);
        if (!t.empty()) {
            out.push_back(t);
        }
    }
    return out;
}

std::string SanitizeValue(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        if (ch != '\r' && ch != '\n') {
            out.push_back(ch);
        }
    }
    return out;
}

}  // namespace

std::string RgbToHex(const RgbColor& color) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", color.r, color.g, color.b);
    return std::string(buf);
}

bool ParseHexRgb(const std::string& hex, RgbColor& out_color) {
    std::string s = Trim(hex);
    if (s.size() == 7 && s[0] == '#') {
        s = s.substr(1);
    }
    if (s.size() != 6) {
        return false;
    }
    for (char ch : s) {
        if (!std::isxdigit(static_cast<unsigned char>(ch))) {
            return false;
        }
    }
    try {
        const unsigned long val = std::stoul(s, nullptr, 16);
        out_color.r = static_cast<uint8_t>((val >> 16) & 0xFFu);
        out_color.g = static_cast<uint8_t>((val >> 8) & 0xFFu);
        out_color.b = static_cast<uint8_t>(val & 0xFFu);
        return true;
    } catch (...) {
        return false;
    }
}

const char* SpeedUnitModeToString(SpeedUnitMode mode) {
    switch (mode) {
        case SpeedUnitMode::AutoBytes:
            return "auto_bytes";
        case SpeedUnitMode::AutoBits:
            return "auto_bits";
        case SpeedUnitMode::FixedKB:
            return "fixed_kb";
        case SpeedUnitMode::FixedMB:
            return "fixed_mb";
        case SpeedUnitMode::FixedKb:
            return "fixed_kbit";
        case SpeedUnitMode::FixedMb:
            return "fixed_mbit";
    }
    return "auto_bytes";
}

SpeedUnitMode ParseSpeedUnitMode(const std::string& s) {
    const std::string low = ToLower(Trim(s));
    if (low == "auto_bits" || low == "bits") {
        return SpeedUnitMode::AutoBits;
    }
    if (low == "fixed_kb") {
        return SpeedUnitMode::FixedKB;
    }
    if (low == "fixed_mb") {
        return SpeedUnitMode::FixedMB;
    }
    if (low == "fixed_kbit") {
        return SpeedUnitMode::FixedKb;
    }
    if (low == "fixed_mbit") {
        return SpeedUnitMode::FixedMb;
    }
    return SpeedUnitMode::AutoBytes;
}

const char* TaskbarPositionToString(TaskbarPosition pos) {
    return (pos == TaskbarPosition::Bottom) ? "bottom" : "top";
}

TaskbarPosition ParseTaskbarPosition(const std::string& s) {
    return (ToLower(Trim(s)) == "bottom") ? TaskbarPosition::Bottom : TaskbarPosition::Top;
}

const char* TaskbarThemeToString(TaskbarTheme theme) {
    switch (theme) {
        case TaskbarTheme::Auto:
            return "auto";
        case TaskbarTheme::Dark:
            return "dark";
        case TaskbarTheme::Light:
            return "light";
        case TaskbarTheme::Custom:
            return "custom";
    }
    return "auto";
}

TaskbarTheme ParseTaskbarTheme(const std::string& s) {
    const std::string low = ToLower(Trim(s));
    if (low == "dark") {
        return TaskbarTheme::Dark;
    }
    if (low == "light") {
        return TaskbarTheme::Light;
    }
    if (low == "custom") {
        return TaskbarTheme::Custom;
    }
    return TaskbarTheme::Auto;
}

void AppConfig::Clamp() {
    font_size = std::clamp(font_size, 7, 48);
    opacity = std::clamp(opacity, 0.2, 1.0);
    taskbar_x_offset = std::clamp(taskbar_x_offset, 0, 16384);

    alert_daily_traffic_mib = std::clamp<uint64_t>(alert_daily_traffic_mib, 1, 1048576);
    alert_cpu_temp_c = std::clamp(alert_cpu_temp_c, 30, 120);
    alert_gpu_temp_c = std::clamp(alert_gpu_temp_c, 30, 120);
    alert_hdd_temp_c = std::clamp(alert_hdd_temp_c, 30, 100);
    alert_mainboard_temp_c = std::clamp(alert_mainboard_temp_c, 30, 110);
    alert_cpu_usage_pct = std::clamp(alert_cpu_usage_pct, 10, 100);
    alert_mem_usage_pct = std::clamp(alert_mem_usage_pct, 10, 100);
    alert_cooldown_seconds = std::clamp(alert_cooldown_seconds, 10, 86400);

    if (visible_items.empty()) {
        visible_items = {"up", "down"};
    }
}

std::string AppConfig::Serialize() const {
    AppConfig copy = *this;
    copy.Clamp();

    std::ostringstream oss;
    oss << "[network]\n";
    oss << "interface=" << SanitizeValue(copy.interface_name) << "\n\n";

    oss << "[general]\n";
    oss << "check_updates_on_startup=" << (copy.check_updates_on_startup ? "true" : "false")
        << "\n\n";

    oss << "[ui]\n";
    oss << "skin=" << SanitizeValue(copy.skin_name) << "\n";
    oss << "language=" << SanitizeValue(copy.language_file) << "\n";
    oss << "show_floating_window=" << (copy.show_floating_window ? "true" : "false") << "\n";
    oss << "show_more_info=" << (copy.show_more_info ? "true" : "false") << "\n";
    oss << "use_custom_font=" << (copy.use_custom_font ? "true" : "false") << "\n";
    oss << "font_family=" << SanitizeValue(copy.font_family) << "\n";
    oss << "font_size=" << copy.font_size << "\n";
    oss << "use_custom_colors=" << (copy.use_custom_colors ? "true" : "false") << "\n";
    oss << "bg_color=" << RgbToHex(copy.bg_color) << "\n";
    oss << "opacity=" << std::fixed << std::setprecision(2) << copy.opacity << "\n";
    oss << "unit_mode=" << SpeedUnitModeToString(copy.unit_mode) << "\n";
    oss << "swap_up_down=" << (copy.swap_up_down ? "true" : "false") << "\n";
    oss << "short_unit=" << (copy.short_unit ? "true" : "false") << "\n";
    oss << "always_on_top=" << (copy.always_on_top ? "true" : "false") << "\n";
    oss << "lock_position=" << (copy.lock_position ? "true" : "false") << "\n";
    oss << "mouse_through=" << (copy.mouse_through ? "true" : "false") << "\n";
    oss << "snap_to_edges=" << (copy.snap_to_edges ? "true" : "false") << "\n";
    oss << "hide_when_fullscreen=" << (copy.hide_when_fullscreen ? "true" : "false") << "\n";
    if (copy.has_window_pos) {
        oss << "window_x=" << copy.window_x << "\n";
        oss << "window_y=" << copy.window_y << "\n";
    }
    oss << "\n";

    oss << "[colors]\n";
    for (const auto& [item, color] : copy.text_colors) {
        oss << DisplayItemNodeName(item) << "=" << RgbToHex(color) << "\n";
    }
    oss << "\n";

    oss << "[taskbar]\n";
    oss << "show_taskbar_window=" << (copy.show_taskbar_window ? "true" : "false") << "\n";
    oss << "position=" << TaskbarPositionToString(copy.taskbar_position) << "\n";
    oss << "theme=" << TaskbarThemeToString(copy.taskbar_theme) << "\n";
    oss << "bg_color=" << RgbToHex(copy.taskbar_bg_color) << "\n";
    oss << "text_color=" << RgbToHex(copy.taskbar_text_color) << "\n";
    oss << "x_offset=" << copy.taskbar_x_offset << "\n";
    oss << "visible_items=" << SanitizeValue(JoinComma(copy.visible_items)) << "\n\n";

    oss << "[alerts]\n";
    oss << "daily_traffic_enabled=" << (copy.alert_daily_traffic_enabled ? "true" : "false")
        << "\n";
    oss << "daily_traffic_mib=" << copy.alert_daily_traffic_mib << "\n";
    oss << "cpu_temp_enabled=" << (copy.alert_cpu_temp_enabled ? "true" : "false") << "\n";
    oss << "cpu_temp_c=" << copy.alert_cpu_temp_c << "\n";
    oss << "gpu_temp_enabled=" << (copy.alert_gpu_temp_enabled ? "true" : "false") << "\n";
    oss << "gpu_temp_c=" << copy.alert_gpu_temp_c << "\n";
    oss << "hdd_temp_enabled=" << (copy.alert_hdd_temp_enabled ? "true" : "false") << "\n";
    oss << "hdd_temp_c=" << copy.alert_hdd_temp_c << "\n";
    oss << "mainboard_temp_enabled=" << (copy.alert_mainboard_temp_enabled ? "true" : "false")
        << "\n";
    oss << "mainboard_temp_c=" << copy.alert_mainboard_temp_c << "\n";
    oss << "cpu_usage_enabled=" << (copy.alert_cpu_usage_enabled ? "true" : "false") << "\n";
    oss << "cpu_usage_pct=" << copy.alert_cpu_usage_pct << "\n";
    oss << "mem_usage_enabled=" << (copy.alert_mem_usage_enabled ? "true" : "false") << "\n";
    oss << "mem_usage_pct=" << copy.alert_mem_usage_pct << "\n";
    oss << "cooldown_seconds=" << copy.alert_cooldown_seconds << "\n\n";

    oss << "[hotkeys]\n";
    oss << "toggle_floating=" << SanitizeValue(copy.hotkey_toggle_floating) << "\n";
    oss << "toggle_taskbar=" << SanitizeValue(copy.hotkey_toggle_taskbar) << "\n";
    oss << "toggle_mouse_through=" << SanitizeValue(copy.hotkey_toggle_mouse_through) << "\n";
    oss << "toggle_lock_position=" << SanitizeValue(copy.hotkey_toggle_lock_position) << "\n";
    oss << "open_options=" << SanitizeValue(copy.hotkey_open_options) << "\n";
    oss << "open_history=" << SanitizeValue(copy.hotkey_open_history) << "\n\n";

    oss << "[plugins]\n";
    oss << "disabled=" << SanitizeValue(JoinComma(copy.disabled_plugins)) << "\n";

    return oss.str();
}

bool AppConfig::Parse(const std::string& content) {
    std::istringstream iss(content);
    std::string line;
    std::string section;
    bool saw_x = false;
    bool saw_y = false;

    while (std::getline(iss, line)) {
        const std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
            continue;
        }
        if (trimmed.front() == '[' && trimmed.back() == ']') {
            section = ToLower(Trim(trimmed.substr(1, trimmed.size() - 2)));
            continue;
        }

        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = ToLower(Trim(trimmed.substr(0, eq)));
        const std::string val = Trim(trimmed.substr(eq + 1));

        if (section == "network") {
            if (key == "interface") {
                interface_name = val;
            }
        } else if (section == "general") {
            if (key == "check_updates_on_startup") {
                check_updates_on_startup = ParseBool(val, check_updates_on_startup);
            }
        } else if (section == "ui") {
            if (key == "skin") {
                skin_name = val;
            } else if (key == "language") {
                language_file = val;
            } else if (key == "show_floating_window") {
                show_floating_window = ParseBool(val, show_floating_window);
            } else if (key == "show_more_info") {
                show_more_info = ParseBool(val, show_more_info);
            } else if (key == "use_custom_font") {
                use_custom_font = ParseBool(val, use_custom_font);
            } else if (key == "font_family") {
                font_family = val;
            } else if (key == "font_size") {
                font_size = ParseInt(val, font_size);
            } else if (key == "use_custom_colors") {
                use_custom_colors = ParseBool(val, use_custom_colors);
            } else if (key == "bg_color") {
                RgbColor c;
                if (ParseHexRgb(val, c)) {
                    bg_color = c;
                }
            } else if (key == "opacity") {
                opacity = ParseDouble(val, opacity);
            } else if (key == "unit_mode") {
                unit_mode = ParseSpeedUnitMode(val);
            } else if (key == "swap_up_down") {
                swap_up_down = ParseBool(val, swap_up_down);
            } else if (key == "short_unit") {
                short_unit = ParseBool(val, short_unit);
            } else if (key == "always_on_top") {
                always_on_top = ParseBool(val, always_on_top);
            } else if (key == "lock_position") {
                lock_position = ParseBool(val, lock_position);
            } else if (key == "mouse_through") {
                mouse_through = ParseBool(val, mouse_through);
            } else if (key == "snap_to_edges") {
                snap_to_edges = ParseBool(val, snap_to_edges);
            } else if (key == "hide_when_fullscreen") {
                hide_when_fullscreen = ParseBool(val, hide_when_fullscreen);
            } else if (key == "window_x") {
                window_x = ParseInt(val, window_x);
                saw_x = true;
            } else if (key == "window_y") {
                window_y = ParseInt(val, window_y);
                saw_y = true;
            }
        } else if (section == "colors") {
            DisplayItem item;
            RgbColor c;
            if (ParseDisplayItemName(key, item) && ParseHexRgb(val, c)) {
                text_colors[item] = c;
            }
        } else if (section == "taskbar") {
            if (key == "show_taskbar_window") {
                show_taskbar_window = ParseBool(val, show_taskbar_window);
            } else if (key == "position") {
                taskbar_position = ParseTaskbarPosition(val);
            } else if (key == "theme") {
                taskbar_theme = ParseTaskbarTheme(val);
            } else if (key == "bg_color") {
                RgbColor c;
                if (ParseHexRgb(val, c)) {
                    taskbar_bg_color = c;
                }
            } else if (key == "text_color") {
                RgbColor c;
                if (ParseHexRgb(val, c)) {
                    taskbar_text_color = c;
                }
            } else if (key == "x_offset") {
                taskbar_x_offset = ParseInt(val, taskbar_x_offset);
            } else if (key == "visible_items") {
                const auto parsed = SplitComma(val);
                if (!parsed.empty()) {
                    visible_items = parsed;
                }
            }
        } else if (section == "alerts") {
            if (key == "daily_traffic_enabled") {
                alert_daily_traffic_enabled = ParseBool(val, alert_daily_traffic_enabled);
            } else if (key == "daily_traffic_mib") {
                alert_daily_traffic_mib = ParseUint64(val, alert_daily_traffic_mib);
            } else if (key == "cpu_temp_enabled") {
                alert_cpu_temp_enabled = ParseBool(val, alert_cpu_temp_enabled);
            } else if (key == "cpu_temp_c") {
                alert_cpu_temp_c = ParseInt(val, alert_cpu_temp_c);
            } else if (key == "gpu_temp_enabled") {
                alert_gpu_temp_enabled = ParseBool(val, alert_gpu_temp_enabled);
            } else if (key == "gpu_temp_c") {
                alert_gpu_temp_c = ParseInt(val, alert_gpu_temp_c);
            } else if (key == "hdd_temp_enabled") {
                alert_hdd_temp_enabled = ParseBool(val, alert_hdd_temp_enabled);
            } else if (key == "hdd_temp_c") {
                alert_hdd_temp_c = ParseInt(val, alert_hdd_temp_c);
            } else if (key == "mainboard_temp_enabled") {
                alert_mainboard_temp_enabled = ParseBool(val, alert_mainboard_temp_enabled);
            } else if (key == "mainboard_temp_c") {
                alert_mainboard_temp_c = ParseInt(val, alert_mainboard_temp_c);
            } else if (key == "cpu_usage_enabled") {
                alert_cpu_usage_enabled = ParseBool(val, alert_cpu_usage_enabled);
            } else if (key == "cpu_usage_pct") {
                alert_cpu_usage_pct = ParseInt(val, alert_cpu_usage_pct);
            } else if (key == "mem_usage_enabled") {
                alert_mem_usage_enabled = ParseBool(val, alert_mem_usage_enabled);
            } else if (key == "mem_usage_pct") {
                alert_mem_usage_pct = ParseInt(val, alert_mem_usage_pct);
            } else if (key == "cooldown_seconds") {
                alert_cooldown_seconds = ParseInt(val, alert_cooldown_seconds);
            }
        } else if (section == "hotkeys") {
            if (key == "toggle_floating") {
                hotkey_toggle_floating = val;
            } else if (key == "toggle_taskbar") {
                hotkey_toggle_taskbar = val;
            } else if (key == "toggle_mouse_through") {
                hotkey_toggle_mouse_through = val;
            } else if (key == "toggle_lock_position") {
                hotkey_toggle_lock_position = val;
            } else if (key == "open_options") {
                hotkey_open_options = val;
            } else if (key == "open_history") {
                hotkey_open_history = val;
            }
        } else if (section == "plugins") {
            if (key == "disabled") {
                disabled_plugins = SplitComma(val);
            }
        }
    }

    if (saw_x && saw_y) {
        has_window_pos = true;
    }
    Clamp();
    return true;
}

bool AppConfig::LoadFromFile(const std::filesystem::path& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return Parse(oss.str());
}

bool AppConfig::SaveToFile(const std::filesystem::path& path) const {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }

    const std::filesystem::path tmp = path.string() + ".tmp";
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return false;
        }
        const std::string data = Serialize();
        ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!ofs.good()) {
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

bool AppConfig::IsPluginDisabled(const std::string& plugin_id) const {
    return std::find(disabled_plugins.begin(), disabled_plugins.end(), plugin_id) !=
           disabled_plugins.end();
}

void AppConfig::SetPluginDisabled(const std::string& plugin_id, bool disabled) {
    auto it = std::find(disabled_plugins.begin(), disabled_plugins.end(), plugin_id);
    if (disabled) {
        if (it == disabled_plugins.end()) {
            disabled_plugins.push_back(plugin_id);
        }
    } else {
        if (it != disabled_plugins.end()) {
            disabled_plugins.erase(it);
        }
    }
}

}  // namespace tm_linux
