#include "core/skin_loader.h"

#include <tinyxml2.h>

#include <algorithm>
#include <cctype>
#include <fstream>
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

std::string StripOuterQuotes(const std::string& s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

void StripUtf8Bom(std::string& s) {
    if (s.size() >= 3 &&
        static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB &&
        static_cast<unsigned char>(s[2]) == 0xBF) {
        s.erase(0, 3);
    }
}

bool ParseBool(const std::string& value, bool default_val) {
    std::string v = Trim(value);
    std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    if (v == "1" || v == "true" || v == "yes") {
        return true;
    }
    if (v == "0" || v == "false" || v == "no") {
        return false;
    }
    return default_val;
}

int ParseInt(const std::string& value, int default_val) {
    try {
        std::string v = Trim(value);
        if (v.empty()) {
            return default_val;
        }
        return std::stoi(v);
    } catch (...) {
        return default_val;
    }
}

TextAlignment ParseAlign(int val) {
    switch (val) {
        case 1:
            return TextAlignment::Right;
        case 2:
            return TextAlignment::Center;
        case 3:
            return TextAlignment::Side;
        default:
            return TextAlignment::Left;
    }
}

std::vector<RgbColor> ParseColorList(const std::string& csv) {
    std::vector<RgbColor> colors;
    std::stringstream ss(csv);
    std::string token;
    while (std::getline(ss, token, ',')) {
        token = Trim(token);
        if (token.empty()) {
            continue;
        }
        try {
            unsigned long val = std::stoul(token);
            colors.push_back(RgbColor::FromColorRef(static_cast<uint32_t>(val)));
        } catch (...) {
            // Skip invalid color entry
        }
    }
    return colors;
}

void ApplyFontStyleBitmask(int style, SkinFontInfo& font) {
    font.bold = (style & 1) != 0;
    font.italic = (style & 2) != 0;
    font.underline = (style & 4) != 0;
    font.strike_out = (style & 8) != 0;
}

void ResolveBackgroundImages(const std::filesystem::path& skin_dir, SkinData& skin) {
    std::error_code ec;
    const auto bg_png = skin_dir / "background.png";
    const auto bgl_png = skin_dir / "background_l.png";
    if (std::filesystem::is_regular_file(bg_png, ec) &&
        std::filesystem::is_regular_file(bgl_png, ec)) {
        skin.background_s_path = bg_png;
        skin.background_l_path = bgl_png;
        return;
    }

    const auto bg_bmp = skin_dir / "background.bmp";
    const auto bgl_bmp = skin_dir / "background_l.bmp";
    if (std::filesystem::is_regular_file(bg_bmp, ec)) {
        skin.background_s_path = bg_bmp;
    } else if (std::filesystem::is_regular_file(bg_png, ec)) {
        skin.background_s_path = bg_png;
    }

    if (std::filesystem::is_regular_file(bgl_bmp, ec)) {
        skin.background_l_path = bgl_bmp;
    } else if (std::filesystem::is_regular_file(bgl_png, ec)) {
        skin.background_l_path = bgl_png;
    }
}

void ParseXmlLayoutBlock(const tinyxml2::XMLElement* elem, SkinLayout& out_layout) {
    if (elem == nullptr) {
        return;
    }
    out_layout.width = elem->IntAttribute("width", out_layout.width);
    out_layout.height = elem->IntAttribute("height", out_layout.height);

    for (const auto* child = elem->FirstChildElement(); child != nullptr;
         child = child->NextSiblingElement()) {
        DisplayItem item{};
        if (!ParseDisplayItemName(child->Name(), item)) {
            continue;
        }
        SkinItemLayout layout_item;
        layout_item.x = child->IntAttribute("x", 0);
        layout_item.y = child->IntAttribute("y", 0);
        layout_item.width = child->IntAttribute("width", 0);
        layout_item.align = ParseAlign(child->IntAttribute("align", 0));
        if (const char* show_attr = child->Attribute("show")) {
            layout_item.show = ParseBool(show_attr, true);
        } else {
            layout_item.show = true;
        }
        out_layout.items[item] = layout_item;
    }
}

bool LoadSkinXml(const std::filesystem::path& xml_path,
                 SkinData& skin,
                 std::string* error_message) {
    tinyxml2::XMLDocument doc;
    if (doc.LoadFile(xml_path.c_str()) != tinyxml2::XML_SUCCESS) {
        if (error_message != nullptr) {
            *error_message = std::string("Failed to parse skin.xml: ") + doc.ErrorStr();
        }
        return false;
    }

    const auto* root = doc.RootElement();
    if (root == nullptr) {
        if (error_message != nullptr) {
            *error_message = "skin.xml has no root element";
        }
        return false;
    }

    skin.loaded_from_xml = true;

    if (const auto* skin_node = root->FirstChildElement("skin")) {
        if (const auto* color_node = skin_node->FirstChildElement("text_color")) {
            if (const char* txt = color_node->GetText()) {
                skin.text_colors = ParseColorList(txt);
            }
        }
        if (const auto* spec_node = skin_node->FirstChildElement("specify_each_item_color")) {
            if (const char* txt = spec_node->GetText()) {
                skin.specify_each_item_color = ParseBool(txt, false);
            }
        }
        if (const auto* author_node = skin_node->FirstChildElement("skin_author")) {
            if (const char* txt = author_node->GetText()) {
                skin.author = txt;
            }
        }
        if (const auto* font_node = skin_node->FirstChildElement("font")) {
            if (const char* name = font_node->Attribute("name")) {
                skin.font.name = name;
            }
            skin.font.size = font_node->IntAttribute("size", skin.font.size);
            ApplyFontStyleBitmask(font_node->IntAttribute("style", 0), skin.font);
        }
        if (const auto* disp_node = skin_node->FirstChildElement("display_text")) {
            for (const auto* child = disp_node->FirstChildElement(); child != nullptr;
                 child = child->NextSiblingElement()) {
                DisplayItem item{};
                if (ParseDisplayItemName(child->Name(), item)) {
                    const char* txt = child->GetText();
                    skin.display_text[item] = (txt != nullptr) ? std::string(txt) : std::string();
                }
            }
        }
    }

    if (const auto* layout_node = root->FirstChildElement("layout")) {
        skin.text_height = layout_node->IntAttribute("text_height", skin.text_height);
        if (const char* no_label_attr = layout_node->Attribute("no_label")) {
            skin.no_label = ParseBool(no_label_attr, false);
        }
        ParseXmlLayoutBlock(layout_node->FirstChildElement("layout_l"), skin.layout_l);
        ParseXmlLayoutBlock(layout_node->FirstChildElement("layout_s"), skin.layout_s);
    }

    if (const auto* preview_node = root->FirstChildElement("preview")) {
        skin.preview_width = preview_node->IntAttribute("width", skin.preview_width);
        skin.preview_height = preview_node->IntAttribute("height", skin.preview_height);
        if (const auto* l_node = preview_node->FirstChildElement("l")) {
            skin.preview_x_l = l_node->IntAttribute("x", skin.preview_x_l);
            skin.preview_y_l = l_node->IntAttribute("y", skin.preview_y_l);
        }
        if (const auto* s_node = preview_node->FirstChildElement("s")) {
            skin.preview_x_s = s_node->IntAttribute("x", skin.preview_x_s);
            skin.preview_y_s = s_node->IntAttribute("y", skin.preview_y_s);
        }
    }

    if (const auto* plugin_node = root->FirstChildElement("plugin_map")) {
        for (const auto* child = plugin_node->FirstChildElement(); child != nullptr;
             child = child->NextSiblingElement()) {
            const char* txt = child->GetText();
            if (txt != nullptr) {
                skin.plugin_map[child->Name()] = txt;
            }
        }
    }

    return true;
}

using IniMap = std::map<std::string, std::map<std::string, std::string>>;

bool ParseSimpleIni(const std::filesystem::path& ini_path, IniMap& out_ini) {
    std::ifstream ifs(ini_path);
    if (!ifs.is_open()) {
        return false;
    }

    std::string section;
    std::string line;
    bool first_line = true;
    while (std::getline(ifs, line)) {
        if (first_line) {
            StripUtf8Bom(line);
            first_line = false;
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#') {
            continue;
        }
        if (trimmed.front() == '[' && trimmed.back() == ']') {
            section = Trim(trimmed.substr(1, trimmed.size() - 2));
            continue;
        }
        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        std::string key = Trim(trimmed.substr(0, eq));
        std::string val = Trim(trimmed.substr(eq + 1));
        out_ini[section][key] = val;
    }
    return true;
}

std::string IniGet(const IniMap& ini,
                   const std::string& section,
                   const std::string& key,
                   const std::string& default_val = {}) {
    auto sec_it = ini.find(section);
    if (sec_it == ini.end()) {
        return default_val;
    }
    auto key_it = sec_it->second.find(key);
    if (key_it == sec_it->second.end()) {
        return default_val;
    }
    return key_it->second;
}

bool LoadSkinIni(const std::filesystem::path& ini_path,
                 SkinData& skin,
                 std::string* error_message) {
    IniMap ini;
    if (!ParseSimpleIni(ini_path, ini)) {
        if (error_message != nullptr) {
            *error_message = "Failed to open skin.ini: " + ini_path.string();
        }
        return false;
    }

    skin.loaded_from_xml = false;

    const std::string colors_str = IniGet(ini, "skin", "text_color");
    if (!colors_str.empty()) {
        skin.text_colors = ParseColorList(colors_str);
    }
    skin.specify_each_item_color =
        ParseBool(IniGet(ini, "skin", "specify_each_item_color", "0"), false);
    skin.author = StripOuterQuotes(IniGet(ini, "skin", "skin_author", "unknow"));
    skin.font.name = StripOuterQuotes(IniGet(ini, "skin", "font_name", ""));
    skin.font.size = ParseInt(IniGet(ini, "skin", "font_size", "10"), 10);
    ApplyFontStyleBitmask(ParseInt(IniGet(ini, "skin", "font_style", "0"), 0), skin.font);

    const std::pair<DisplayItem, const char*> text_keys[] = {
        {DisplayItem::Up, "up_string"},
        {DisplayItem::Down, "down_string"},
        {DisplayItem::Cpu, "cpu_string"},
        {DisplayItem::Memory, "memory_string"},
    };
    for (const auto& [item, key] : text_keys) {
        const std::string val = IniGet(ini, "skin", key);
        if (!val.empty()) {
            skin.display_text[item] = StripOuterQuotes(val);
        }
    }

    skin.text_height = ParseInt(IniGet(ini, "layout", "text_height", "20"), 20);
    skin.no_label = ParseBool(IniGet(ini, "layout", "no_text", "0"), false);
    skin.preview_width = ParseInt(IniGet(ini, "layout", "preview_width", "238"), 238);
    skin.preview_height = ParseInt(IniGet(ini, "layout", "preview_height", "105"), 105);
    skin.preview_x_l = ParseInt(IniGet(ini, "layout", "preview_x_l", "0"), 0);
    skin.preview_y_l = ParseInt(IniGet(ini, "layout", "preview_y_l", "47"), 47);
    skin.preview_x_s = ParseInt(IniGet(ini, "layout", "preview_x_s", "0"), 0);
    skin.preview_y_s = ParseInt(IniGet(ini, "layout", "preview_y_s", "0"), 0);

    skin.layout_l.width = ParseInt(IniGet(ini, "layout", "width_l", "220"), 220);
    skin.layout_l.height = ParseInt(IniGet(ini, "layout", "height_l", "43"), 43);
    skin.layout_s.width = ParseInt(IniGet(ini, "layout", "width_s", "220"), 220);
    skin.layout_s.height = ParseInt(IniGet(ini, "layout", "height_s", "28"), 28);

    struct IniItemSpec {
        DisplayItem item;
        const char* prefix;
        bool default_show_l;
        bool default_show_s;
    };
    const IniItemSpec item_specs[] = {
        {DisplayItem::Up, "up", true, true},
        {DisplayItem::Down, "down", true, true},
        {DisplayItem::Cpu, "cpu", true, false},
        {DisplayItem::Memory, "memory", true, false},
    };

    for (const auto& spec : item_specs) {
        const std::string p(spec.prefix);
        SkinItemLayout l_item;
        l_item.x = ParseInt(IniGet(ini, "layout", p + "_x_l", "0"), 0);
        l_item.y = ParseInt(IniGet(ini, "layout", p + "_y_l", "0"), 0);
        l_item.width = ParseInt(IniGet(ini, "layout", p + "_width_l", "0"), 0);
        l_item.align = ParseAlign(ParseInt(IniGet(ini, "layout", p + "_align_l", "0"), 0));
        l_item.show = ParseBool(
            IniGet(ini, "layout", "show_" + p + "_l", spec.default_show_l ? "1" : "0"),
            spec.default_show_l);
        skin.layout_l.items[spec.item] = l_item;

        SkinItemLayout s_item;
        s_item.x = ParseInt(IniGet(ini, "layout", p + "_x_s", "0"), 0);
        s_item.y = ParseInt(IniGet(ini, "layout", p + "_y_s", "0"), 0);
        s_item.width = ParseInt(IniGet(ini, "layout", p + "_width_s", "0"), 0);
        s_item.align = ParseAlign(ParseInt(IniGet(ini, "layout", p + "_align_s", "0"), 0));
        s_item.show = ParseBool(
            IniGet(ini, "layout", "show_" + p + "_s", spec.default_show_s ? "1" : "0"),
            spec.default_show_s);
        skin.layout_s.items[spec.item] = s_item;
    }

    return true;
}

}  // namespace

RgbColor SkinData::ColorForIndex(std::size_t index) const {
    if (text_colors.empty()) {
        return RgbColor{0, 0, 0};
    }
    if (!specify_each_item_color || index >= text_colors.size()) {
        return text_colors.front();
    }
    return text_colors[index];
}

bool ParseDisplayItemName(const std::string& node_name, DisplayItem& out_item) {
    if (node_name == "up") {
        out_item = DisplayItem::Up;
    } else if (node_name == "down") {
        out_item = DisplayItem::Down;
    } else if (node_name == "total_speed") {
        out_item = DisplayItem::TotalSpeed;
    } else if (node_name == "today_traffic") {
        out_item = DisplayItem::TodayTraffic;
    } else if (node_name == "cpu") {
        out_item = DisplayItem::Cpu;
    } else if (node_name == "memory") {
        out_item = DisplayItem::Memory;
    } else if (node_name == "gpu") {
        out_item = DisplayItem::GpuUsage;
    } else if (node_name == "cpu_temperature") {
        out_item = DisplayItem::CpuTemp;
    } else if (node_name == "gpu_temperature") {
        out_item = DisplayItem::GpuTemp;
    } else if (node_name == "hdd_temperature") {
        out_item = DisplayItem::HddTemp;
    } else if (node_name == "main_board_temperature") {
        out_item = DisplayItem::MainBoardTemp;
    } else if (node_name == "hdd") {
        out_item = DisplayItem::HddUsage;
    } else if (node_name == "cpu_freq") {
        out_item = DisplayItem::CpuFreq;
    } else {
        return false;
    }
    return true;
}

const char* DisplayItemNodeName(DisplayItem item) {
    switch (item) {
        case DisplayItem::Up:
            return "up";
        case DisplayItem::Down:
            return "down";
        case DisplayItem::TotalSpeed:
            return "total_speed";
        case DisplayItem::TodayTraffic:
            return "today_traffic";
        case DisplayItem::Cpu:
            return "cpu";
        case DisplayItem::Memory:
            return "memory";
        case DisplayItem::GpuUsage:
            return "gpu";
        case DisplayItem::CpuTemp:
            return "cpu_temperature";
        case DisplayItem::GpuTemp:
            return "gpu_temperature";
        case DisplayItem::HddTemp:
            return "hdd_temperature";
        case DisplayItem::MainBoardTemp:
            return "main_board_temperature";
        case DisplayItem::HddUsage:
            return "hdd";
        case DisplayItem::CpuFreq:
            return "cpu_freq";
    }
    return "";
}

bool LoadSkinFromDirectory(const std::filesystem::path& skin_dir,
                           SkinData& out_skin,
                           std::string* error_message) {
    out_skin = SkinData{};
    out_skin.directory = skin_dir;
    out_skin.name = skin_dir.filename().string();

    std::error_code ec;
    const auto xml_path = skin_dir / "skin.xml";
    const auto ini_path = skin_dir / "skin.ini";

    bool ok = false;
    if (std::filesystem::is_regular_file(xml_path, ec)) {
        ok = LoadSkinXml(xml_path, out_skin, error_message);
    } else if (std::filesystem::is_regular_file(ini_path, ec)) {
        ok = LoadSkinIni(ini_path, out_skin, error_message);
    } else {
        if (error_message != nullptr) {
            *error_message = "Neither skin.xml nor skin.ini found in " + skin_dir.string();
        }
        return false;
    }

    if (ok) {
        ResolveBackgroundImages(skin_dir, out_skin);
    }
    return ok;
}

}  // namespace tm_linux
