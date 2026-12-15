#pragma once

#include <cstdint>
#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <map>
#include <string>
#include <vector>

namespace tm_linux {

struct RgbColor {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    static RgbColor FromColorRef(uint32_t colorref) {
        return RgbColor{
            static_cast<uint8_t>(colorref & 0xFFu),
            static_cast<uint8_t>((colorref >> 8) & 0xFFu),
            static_cast<uint8_t>((colorref >> 16) & 0xFFu),
        };
    }
};

enum class TextAlignment : int {
    Left = 0,
    Right = 1,
    Center = 2,
    Side = 3,
};

enum class DisplayItem {
    Up,
    Down,
    TotalSpeed,
    TodayTraffic,
    Cpu,
    Memory,
    GpuUsage,
    CpuTemp,
    GpuTemp,
    HddTemp,
    MainBoardTemp,
    HddUsage,
    CpuFreq,
};

struct SkinFontInfo {
    std::string name;
    int size = 10;
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strike_out = false;
};

struct SkinItemLayout {
    int x = 0;
    int y = 0;
    int width = 0;
    TextAlignment align = TextAlignment::Left;
    bool show = false;
};

struct SkinLayout {
    int width = 220;
    int height = 43;
    std::map<DisplayItem, SkinItemLayout> items;
};

struct SkinData {
    std::string name;
    std::filesystem::path directory;
    bool loaded_from_xml = false;

    std::vector<RgbColor> text_colors;
    bool specify_each_item_color = false;
    std::string author = "unknow";
    SkinFontInfo font;
    std::map<DisplayItem, std::string> display_text;

    int text_height = 20;
    bool no_label = false;

    SkinLayout layout_l;  // Expanded ("show more info")
    SkinLayout layout_s;  // Compact

    int preview_width = 238;
    int preview_height = 105;
    int preview_x_l = 0;
    int preview_y_l = 47;
    int preview_x_s = 0;
    int preview_y_s = 0;

    std::map<std::string, std::string> plugin_map;

    std::filesystem::path background_s_path;
    std::filesystem::path background_l_path;

    // Returns color for item index (falls back to first color or black).
    RgbColor ColorForIndex(std::size_t index) const;
};

// Maps XML node name (e.g. "up", "cpu_temperature") to DisplayItem.
bool ParseDisplayItemName(const std::string& node_name, DisplayItem& out_item);

// Returns canonical XML node name for DisplayItem.
const char* DisplayItemNodeName(DisplayItem item);

// Loads a skin from a skin directory (prefers skin.xml, falls back to skin.ini).
bool LoadSkinFromDirectory(const std::filesystem::path& skin_dir,
                           SkinData& out_skin,
                           std::string* error_message = nullptr);

}  // namespace tm_linux
