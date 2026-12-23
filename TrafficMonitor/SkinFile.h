#pragma once
#include "CommonData.h"
#include "TinyXml2Helper.h"
#include "DrawCommon.h"
#include <gdiplus.h>

class CSkinFile
{
public:
    CSkinFile();
    ~CSkinFile();


    //
    bool Load(const wstring& skin_name);

    struct SkinInfo
    {
        std::vector<COLORREF> text_color;
        bool specify_each_item_color{};
        wstring skin_author;
        FontInfo font_info;
        DispStrings display_text;

        COLORREF TextColor(size_t i) const
        {
            if (i >= 0 && i < text_color.size())
                return text_color[i];
            else if (!text_color.empty())
                return text_color.front();
            else
                return 0;
        }
    };

    enum class Alignment
    {
        LEFT,
        RIGHT,
        CENTER,
        SIDE
    };

    struct LayoutItem
    {
        int x{};
        int y{};
        int width{};
        Alignment align{};
        bool show{};
    };

    struct Layout
    {
        int width{};
        int height{};
        std::map<CommonDisplayItem, LayoutItem> layout_items;
        LayoutItem GetItem(CommonDisplayItem display_item) const
        {
            auto iter = layout_items.find(display_item);
            if (iter != layout_items.end())
                return iter->second;
            return LayoutItem();
        }
    };

    struct LayoutInfo
    {
        int text_height{};
        bool no_label{};
        Layout layout_l;
        Layout layout_s;
    };

    struct PreviewInfo
    {
        struct Pos
        {
            int x{};
            int y{};
        };
        int width{};
        int height{};
        Pos l_pos;
        Pos s_pos;
    };

    const SkinInfo& GetSkinInfo() const { return m_skin_info; }
    const LayoutInfo& GetLayoutInfo() const { return m_layout_info; }
    const PreviewInfo& GetPreviewInfo() const { return m_preview_info; }

    const CImage& GetBackgroundL() const { return m_background_l; }
    const CImage& GetBackgroundS() const { return m_background_s; }

    bool IsPNG() const { return m_is_png; }
    void SetAlpha(int alpha);

    void SetSettingData(const SkinSettingData& setting_data);

    void DrawPreview(CDC* pDC, CRect rect);

    void DrawInfo(CDC* pDC, bool show_more_info);

    static string GetDisplayItemXmlNodeName(DisplayItem display_item);

    void GetSkinDisplayItems(std::set<CommonDisplayItem>& skin_all_items) const;

private:
    bool LoadFromXml(const wstring& file_path);
    void LoadFromIni(const wstring& file_path);

    CSkinFile::Layout LayoutFromXmlNode(tinyxml2::XMLElement* ele);

    struct DrawStr
    {
        CString label;
        CString value;
        CString GetStr() const
        {
            return label + value;
        }
    };

    static void DrawSkinText(IDrawCommon& drawer, DrawStr draw_str, CRect rect, COLORREF color, Alignment align);

    void DrawItemsInfo(IDrawCommon& drawer, Layout& layout, CFont& font) const;

private:
    SkinInfo m_skin_info;
    LayoutInfo m_layout_info;
    PreviewInfo m_preview_info;
    std::map<std::string, std::string> m_plugin_map;

    CFont m_font;
    CImage m_background_s;
    CImage m_background_l;
    bool m_is_png{};
    Gdiplus::Image* m_background_png_s{};
    Gdiplus::Image* m_background_png_l{};
    int m_alpha{ 255 };
    SkinSettingData m_setting_data;
    bool m_is_error{ false };
};
