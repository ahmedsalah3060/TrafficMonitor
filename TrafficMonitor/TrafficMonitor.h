
//

#pragma once

#ifndef __AFXWIN_H__
#error "include 'stdafx.h' before including this file for PCH"
#endif

#include "resource.h"
#include "Common.h"
#include "WinVersionHelper.h"
#include "SimpleXML.h"
#include "TaskbarDefaultStyle.h"
#include <map>
#include "OpenHardwareMonitor/OpenHardwareMonitorApi.h"
#include "PluginManager.h"
#include "Nullable.hpp"
#include "TaskBarDlgDrawCommon.h"
#include "DllFunctions.h"
#include "StrTable.h"
#include "PluginUpdateHelper.h"
#include "PluginInterface.h"

// CTrafficMonitorApp:
//


class CTrafficMonitorApp : public CWinApp, public ITrafficMonitor
{
public:
    static CTrafficMonitorApp* self;
    wstring m_module_dir;
    wstring m_appdata_dir;
    wstring m_module_path;
    wstring m_module_path_reg;
    wstring m_config_path;
    wstring m_history_traffic_path;
    wstring m_app_history_traffic_path;
    wstring m_log_path;
    wstring m_skin_path;
    wstring m_system_dir;
    wstring m_config_dir;

    unsigned __int64 m_in_speed{};
    unsigned __int64 m_out_speed{};
    int m_cpu_usage{ -1 };
    int m_memory_usage{ -1 };
    int m_used_memory{};
    int m_total_memory{};
    float m_cpu_temperature{ -1 };
    float m_cpu_freq{ -1 };
    float m_gpu_temperature{ -1 };
    float m_hdd_temperature{ -1 };
    float m_main_board_temperature{ -1 };
    int m_gpu_usage{ -1 };
    int m_hdd_usage{ -1 };

    unsigned __int64 m_today_up_traffic{};
    unsigned __int64 m_today_down_traffic{};

    bool m_cannot_save_config_warning{ true };
    bool m_cannot_save_global_config_warning{ true };

    bool m_module_dir_writable{ true };

    MainWndSettingData m_main_wnd_data;
    TaskBarSettingData m_taskbar_data;
    GeneralSettingData m_general_data;
    MainConfigData m_cfg_data;
    int m_notify_interval;
    bool m_debug_log{};
    bool m_taksbar_transparent_color_enable{};
    bool m_last_light_mode{};
    bool m_show_mouse_panetrate_tip{};
    bool m_show_dot_net_notinstalled_tip{};

    //bool m_is_windows10_fall_creator;
    CWinVersionHelper m_win_version;

    HICON m_notify_icons[MAX_NOTIFY_ICON];

    CTaskbarDefaultStyle m_taskbar_default_style;
    CPluginManager m_plugins;
    CDllFunctions m_dll_functions;
    CStrTable m_str_table;
    CPluginUpdateHelper m_plugin_update;

    CMenu m_main_menu;
    CMenu m_main_menu_plugin;
    CMenu m_main_menu_plugin_sub_menu;
    CMenu m_taskbar_menu;
    CMenu m_taskbar_menu_plugin;
    CMenu m_taskbar_menu_plugin_sub_menu;

#ifndef WITHOUT_TEMPERATURE
    std::shared_ptr<OpenHardwareMonitorApi::IOpenHardwareMonitor> m_pMonitor{};
#endif // !WITHOUT_TEMPERATURE

    CCriticalSection m_minitor_lib_critical;
    CLazyConstructable<class CTaskBarDlgDrawCommonSupport> m_d2d_taskbar_draw_common_support{};

public:
    CTrafficMonitorApp();

    void LoadLanguageConfig();
    void LoadConfig();
    void SaveConfig();
    void LoadPluginDisabledSettings();

    void LoadGlobalConfig();
    void SaveGlobalConfig();

    int DPI(int pixel);
    void DPI(CRect& rect);
    void DPIFromWindow(CWnd* pWnd);
    int GetDpi() const { return m_dpi; }
    void SetDPI(int dpi) { m_dpi = dpi; }

    void CheckUpdate(bool message);
    void CheckUpdateInThread(bool message);
    static UINT CheckUpdateThreadFunc(LPVOID lpParam);
    static UINT InitOpenHardwareMonitorLibThreadFunc(LPVOID lpParam);

    bool SetAutoRun(bool auto_run, bool task_scheduler);
    bool GetAutoRun(wstring* auto_run_path, bool task_scheduler);

    bool SetAutoRunByRegistry(bool auto_run);
    bool SetAutoRunByTaskScheduler(bool auto_run);

    CString GetSystemInfoString();

    void InitMenuResourse();

    HICON GetMenuIcon(UINT id);

    void AutoSelectNotifyIcon();

    bool IsCheckingForUpdate() const { return m_checking_update; }

    void InitOpenHardwareLibInThread();
    void UpdateOpenHardwareMonitorEnableState();

    bool IsForceShowNotifyIcon();

    std::wstring GetPlauginTooltipInfo() const;
    bool IsTaksbarItemDisplayed(CommonDisplayItem item) const;

    void SendSettingsToPlugin();

    static void UpdatePluginMenu(CMenu* pMenu, ITMPlugin* plugin, int plugin_cmd_start_index);

    void CheckWindows11Taskbar();
    bool IsWindows11Taskbar() const { return m_is_windows11_taskbar; }

    bool DPIFromRect(const RECT& rect, UINT* out_dpi_x, UINT* out_dpi_y);

    virtual unsigned int GetThemeColor() const override;
    void SetThemeColor(COLORREF color);

private:
    bool m_no_multistart_warning{};
    bool m_exit_when_start_by_restart_manager{ true };
    int m_dpi{ 96 };

    bool m_checking_update{ false };

    std::map<UINT, HICON> m_menu_icons;

    ULONG_PTR m_gdiplusToken{};

    bool m_is_windows11_taskbar{ false };
    COLORREF m_theme_color{};

public:
    virtual BOOL InitInstance();


    DECLARE_MESSAGE_MAP()
    afx_msg void OnHelp();
    afx_msg void OnFrequentyAskedQuestions();
    afx_msg void OnUpdateLog();
    virtual int ExitInstance();

private:
    virtual int GetAPIVersion() override;
    virtual const wchar_t* GetVersion() override;
    double GetMonitorValue(MonitorItem item) override;
    virtual const wchar_t* GetMonitorValueString(MonitorItem item, int is_main_window = false) override;
    virtual const wchar_t* GetStringRes(const wchar_t* key, const wchar_t* section) override;
public:
    void ShowNotifyMessage(const wchar_t* strMsg) override;
    unsigned short GetLanguageId() const override;
    const wchar_t* GetPluginConfigDir() const override;
    int GetDPI(DPIType type) const override;
    virtual void* GetMainWindowHwnd() override;
    virtual void* GetTaskbarWindowHwnd() override;
};

extern CTrafficMonitorApp theApp;
