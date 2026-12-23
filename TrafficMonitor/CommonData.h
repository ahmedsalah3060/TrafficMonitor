#pragma once
#include "stdafx.h"
#include "TaskbarItemOrderHelper.h"

struct Date
{
    int year{};
    int month{};
    int day{};

    int week() const;

    static bool DateGreater(const Date& a, const Date& b);

    static bool DateEqual(const Date& a, const Date& b);

};

struct HistoryTraffic : public Date
{
    unsigned __int64 up_kBytes{};
    unsigned __int64 down_kBytes{};
    bool mixed{ true };

    unsigned __int64 kBytes() const;

};

#define TRAFFIC_COLOR_BLUE RGB(0, 183, 238)
#define TRAFFIC_COLOR_GREEN RGB(128, 194, 105)
#define TRAFFIC_COLOR_YELLOE RGB(255, 216, 58)
#define TRAFFIC_COLOR_RED RGB(255, 95, 74)
#define TRAFFIC_COLOR_DARK_RED RGB(166, 19, 0)

enum class SpeedUnit
{
    AUTO,
    KBPS,       //KB/s
    MBPS        //MB/s
};


enum HardwareItem
{
    HI_CPU = 1 << 0,        //CPU
    HI_GPU = 1 << 1,
    HI_HDD = 1 << 2,
    HI_MBD = 1 << 3
};

#define DEF_CH L'\"'
struct DispStrings
{
private:
    std::map<CommonDisplayItem, wstring> map_str;

public:
    wstring& Get(CommonDisplayItem item);
    const wstring& GetConst(CommonDisplayItem item) const;

    const std::map<CommonDisplayItem, wstring>& GetAllItems() const;

    bool operator==(const DispStrings& disp_str) const;

    void Load(const std::wstring& plugin_id, const std::wstring& disp_str);

    bool IsInvalid() const;
};

enum class DoubleClickAction
{
    CONNECTION_INFO,
    HISTORY_TRAFFIC,
    SHOW_MORE_INFO,
    OPTIONS,
    TASK_MANAGER,
    SEPCIFIC_APP,
    CHANGE_SKIN,
    NONE
};

enum class ColorMode
{
    Default,
    Light
};

inline int FontSizeToLfHeight(int font_size, int dpi = 0)
{
    if (dpi == 0)
    {
        HDC hDC = ::GetDC(HWND_DESKTOP);
        dpi = GetDeviceCaps(hDC, LOGPIXELSY);
        ::ReleaseDC(HWND_DESKTOP, hDC);
    }
    int lfHeight = -MulDiv(font_size, dpi, 72);
    return lfHeight;
}

struct FontInfo
{
    CString name;
    int size{ 9 };
    bool bold{};
    bool italic{};
    bool underline{};
    bool strike_out{};

    bool operator==(const FontInfo& a) const;

    void Create(CFont& font, int dpi = 0) const
    {
        font.CreateFont(
            FontSizeToLfHeight(size, dpi), // nHeight
            0, // nWidth
            0, // nEscapement
            0, // nOrientation
            (bold ? FW_BOLD : FW_NORMAL), // nWeight
            italic, // bItalic
            underline, // bUnderline
            strike_out, // cStrikeOut
            DEFAULT_CHARSET, // nCharSet
            OUT_DEFAULT_PRECIS, // nOutPrecision
            CLIP_DEFAULT_PRECIS, // nClipPrecision
            DEFAULT_QUALITY, // nQuality
            DEFAULT_PITCH | FF_SWISS, // nPitchAndFamily
            name);
    }
};

enum class HistoryTrafficViewType
{
    HV_DAY,
    HV_WEEK,
    HV_MONTH,
    HV_QUARTER,
    HV_YEAR
};

struct StringSet
{
public:
    bool Contains(const std::wstring& str) const;
    void SetStrContained(const std::wstring& str, bool contained);
    void FromString(const std::wstring& str);
    std::wstring ToString() const;
    void FromVector(const std::vector<std::wstring>& vec);
    std::vector<std::wstring> ToVector() const;
    std::set<std::wstring>& data();
private:
    std::set<std::wstring> string_set;
};

struct LanguageInfo
{
    wstring display_name;
    wstring bcp_47;
    wstring default_font_name;
    wstring translator;
    wstring translator_url;
    WORD language_id{};

    bool operator==(const LanguageInfo& another) const;
    wstring toConfigString() const;
    void fromConfigString(const wstring& config_str);
    bool isEmpty() const;
};

struct MainConfigData
{
    int m_transparency{ 100 };
    bool m_show_more_info{ false };
    bool m_show_task_bar_wnd{ false };
    bool m_hide_main_window;

    int m_position_x;
    int m_position_y;

    bool m_auto_select{ false };
    bool m_select_all{ false };
    string m_connection_name;

    wstring m_skin_name;

    bool skin_auto_adapt{ false };
    wstring skin_name_light_mode;
    wstring skin_name_dark_mode;

    int m_dft_notify_icon = 0;
    int m_notify_icon_selected{};
    bool m_notify_icon_auto_adapt{ false };

    bool m_use_log_scale{ false };
    HistoryTrafficViewType m_view_type{};
    bool m_sunday_first{ true };
    StringSet plugin_disabled;

};

enum class MemoryDisplay
{
    USAGE_PERCENTAGE,
    MEMORY_USED,
    MEMORY_AVAILABLE
};

struct SkinSettingData
{
    FontInfo font;
    DispStrings disp_str;
    std::map<CommonDisplayItem, COLORREF> text_colors{};
    bool specify_each_item_color{};

    bool IsEmpty() const;
    bool operator==(const SkinSettingData& a) const;
};

struct PublicSettingData
{
    bool specify_each_item_color{ false };
    FontInfo font;
    DispStrings disp_str;
    bool speed_short_mode{ false };
    bool separate_value_unit_with_space{ true };
    bool show_tool_tip{ true };
    MemoryDisplay memory_display{ MemoryDisplay::USAGE_PERCENTAGE };

    bool unit_byte{ true };
    SpeedUnit speed_unit;
    bool hide_unit;
    bool hide_percent;
    DoubleClickAction double_click_action;
    wstring double_click_exe;
};

struct MainWndSettingData : public PublicSettingData
{
    std::map<CommonDisplayItem, COLORREF> text_colors{};
    bool swap_up_down{ false };
    bool hide_main_wnd_when_fullscreen;
    bool m_always_on_top{ false };
    bool m_lock_window_pos{ false };
    bool m_mouse_penetrate{ false };
    bool m_alow_out_of_border{ false };

    void FormSkinSettingData(const SkinSettingData& sking_setting_data);
    SkinSettingData ToSkinSettingData() const;
};


struct TaskbarItemColor
{
    COLORREF label{};
    COLORREF value{};

    bool operator==(const TaskbarItemColor& item) const
    {
        return label == item.label && value == item.value;
    }
};

struct TaskBarSettingData : public PublicSettingData
{
    COLORREF  back_color{ RGB(0, 0, 0) };
    COLORREF transparent_color{ RGB(0, 0, 0) };
    COLORREF status_bar_color{ RGB(0, 0, 0) };
    std::map<CommonDisplayItem, TaskbarItemColor> text_colors{};
    int dft_back_color = 0;
    int dft_transparent_color = 0;
    int dft_status_bar_color = 0x005A5A5A;
    int dft_text_colors = 0x00ffffffU;

    bool auto_adapt_light_theme{ true };
    int dark_default_style{ 0 };
    int light_default_style{ -1 };
    bool auto_set_background_color{ false };
    bool auto_save_taskbar_color_settings_to_preset{};
    bool IsTaskbarTransparent() const;
    void SetTaskabrTransparent(bool transparent);

    CTaskbarItemOrderHelper item_order;
    DisplayItemSet display_item{ TDI_UP, TDI_DOWN };
    StringSet plugin_display_item;

    bool show_taskbar_wnd_in_secondary_display{ false };
    int secondary_display_index{};
    bool value_right_align{ false };
    int digits_number{ 4 };
    bool horizontal_arrange{ true };
    bool show_status_bar{ true };
    bool tbar_wnd_on_left{ false };
    bool tbar_wnd_snap{ false };
    bool cm_graph_type{ false };
    bool show_graph_dashed_box{ true };

    int item_space{};
    int vertical_margin{};
    int window_offset_top{};
    int window_offset_left{};
    void ValidItemSpace();
    void ValidVerticalMargin();
    void ValidWindowOffsetTop();
    void ValidWindowOffsetLeft();
    bool avoid_overlap_with_widgets{ false };
    int taskbar_left_space_win11{};
    int taskbar_right_space_win11{};

    bool show_netspeed_figure{ false };
    int netspeed_figure_max_value;
    int netspeed_figure_max_value_unit{};
    unsigned __int64 GetNetspeedFigureMaxValueInBytes() const;
    bool graph_color_following_system{ false };
    COLORREF GetUsageGraphColor() const;

    bool disable_d2d{ false };
    DWORD update_layered_window_error_code{0};
    bool enable_colorful_emoji{ true };

    bool is_windows_web_experience_detected{ false };
};

struct GeneralSettingData
{
    bool check_update_when_start{ true };
    int update_source{};
    bool auto_run{ false };
    bool auto_run_by_task_scheduler{ false };
    bool show_notify_icon{ true };
    bool traffic_tip_enable{ false };
    int traffic_tip_value;
    int traffic_tip_unit{};

    struct NotifyTipSettings
    {
        bool enable;
        int tip_value;
    };
    NotifyTipSettings memory_usage_tip;
    NotifyTipSettings cpu_temp_tip;
    NotifyTipSettings gpu_temp_tip;
    NotifyTipSettings hdd_temp_tip;
    NotifyTipSettings mainboard_temp_tip;


    LanguageInfo language;

    bool show_all_interface{ true };

    enum CpuUsageAcquireMethod
    {
        CA_CPU_TIME,
        CA_PDH
    };
    CpuUsageAcquireMethod cpu_usage_acquire_method{};

    bool portable_mode{ false };
    int monitor_time_span{ 1000 };

    std::wstring hard_disk_name;
    std::wstring cpu_core_name;

    unsigned int hardware_monitor_item{};
    bool IsHardwareEnable(HardwareItem item_type) const
    {
        return hardware_monitor_item & item_type;
    }
    void SetHardwareEnable(HardwareItem item_type, bool enable)
    {
        if (enable)
            hardware_monitor_item |= item_type;
        else
            hardware_monitor_item &= ~item_type;
    }

    StringSet connections_hide;
};

#define MONITOR_TIME_SPAN_MIN 200
#define MONITOR_TIME_SPAN_MAX 30000

class CFlagLocker
{
public:
    CFlagLocker(bool& flag)
        : m_flag(flag)
    {
        m_flag = true;
    }

    ~CFlagLocker()
    {
        m_flag = false;
    }

private:
    bool& m_flag;
};
