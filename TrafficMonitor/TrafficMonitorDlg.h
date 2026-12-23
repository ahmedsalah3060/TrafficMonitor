
//

#pragma once
#pragma comment (lib, "iphlpapi.lib")

#include "NetworkInfoDlg.h"
#include "afxwin.h"
#include "StaticEx.h"
#include "Common.h"
#include "TaskBarDlg.h"
#include "SkinDlg.h"
#include "HistoryTrafficDlg.h"
#include "OptionsDlg.h"
#include "PictureStatic.h"
#include "IconSelectDlg.h"
#include "DrawCommon.h"
#include "IniHelper.h"
#include "LinkStatic.h"
#include "AdapterCommon.h"
#include "AboutDlg.h"
#include "PdhHardwareQuery/CPUUsage.h"
#include "PdhHardwareQuery/CpuFreq.h"
#include "PdhHardwareQuery/GpuUsage.h"
#include "PdhHardwareQuery/DiskUsage.h"
#include "HistoryTrafficFile.h"
#include "AppHistoryTrafficFile.h"
#include "ProcessNetMonitor.h"

class CTrafficMonitorDlg : public CDialog
{
public:
    CTrafficMonitorDlg(CWnd* pParent = NULL);
    ~CTrafficMonitorDlg();
    CTaskBarDlg* GetTaskbarWindow() const;

    static CTrafficMonitorDlg* Instance();

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_TRAFFICMONITOR_DIALOG };
#endif

    const CSkinFile& GetCurSkin() const { return m_skin; }

    CPdhDiskUsage& GetPdhDiskUsageHelper() { return m_disk_usage_helper; }
    bool IsGetDiskUsageByPdh() const { return m_get_disk_usage_by_pdh; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX);


protected:
    HICON m_hIcon;
    NOTIFYICONDATA m_ntIcon;
    CTaskBarDlg* m_tBarDlg{};

    vector<NetWorkConection> m_connections;
    MIB_IFTABLE* m_pIfTable;
    DWORD m_dwSize{};
    int m_connection_selected{ 0 };
    unsigned __int64 m_in_bytes{};
    unsigned __int64 m_out_bytes{};
    unsigned __int64 m_last_in_bytes{};
    unsigned __int64 m_last_out_bytes{};

    CCPUUsage m_cpu_usage_helper;
    CPdhCpuFreq m_cpu_freq_helper;
    CPdhGPUUsage m_gpu_usage_helper;
    CPdhDiskUsage m_disk_usage_helper;

    bool m_get_disk_usage_by_pdh{};

    bool m_first_start{ true };

    // https://www.jianshu.com/p/9d4b68cdbd99
    struct Monitors
    {
        std::vector<MONITORINFO> monitorinfos;

        static BOOL CALLBACK MonitorEnum(HMONITOR hMon, HDC hdc, LPRECT lprcMonitor, LPARAM pData)
        {
            MONITORINFO iMonitor;
            iMonitor.cbSize = sizeof(MONITORINFO);
            GetMonitorInfo(hMon, &iMonitor);

            Monitors* pThis = reinterpret_cast<Monitors*>(pData);
            pThis->monitorinfos.push_back(iMonitor);
            return TRUE;
        }

        Monitors()
        {
            EnumDisplayMonitors(0, 0, MonitorEnum, (LPARAM)this);
        }
    };

    vector<CRect> m_screen_rects;
    vector<CRect> m_last_screen_rects;
    CSize m_screen_size;
    CSkinFile m_skin;
    CommonDisplayItem m_clicked_item;

    int m_restart_cnt{ -1 };
    unsigned int m_timer_cnt{};
    unsigned int m_taskbar_timer_cnt{0};
    unsigned int m_monitor_time_cnt{};
    int m_zero_speed_cnt{};
    int m_insert_to_taskbar_cnt{};
    int m_cannot_insert_to_task_bar_warning{ true };

    static unsigned int m_WM_TASKBARCREATED;

    int m_skin_selected{};

    SYSTEMTIME m_start_time;
    CHistoryTrafficFile m_history_traffic{ theApp.m_history_traffic_path };
    CAppHistoryTrafficFile m_app_history_traffic{ theApp.m_app_history_traffic_path };
    CProcessNetMonitor m_process_net_monitor;

    CToolTipCtrl m_tool_tips;

    bool m_connection_change_flag{ false };
    bool m_is_foreground_fullscreen{ false };
    bool m_menu_popuped{ false };

    HDC m_desktop_dc;

    string m_connection_name_preferd{ theApp.m_cfg_data.m_connection_name };

    void DoMonitorAcquisition();
    static UINT MonitorThreadCallback(LPVOID dwUser);
    bool m_monitor_data_required{ false };
    bool m_is_thread_exit{ false };
    CEvent m_threadExitEvent;
public:
    void ExitMonitorThread();

protected:
    CString GetMouseTipsInfo();
    void SetTransparency();
    void SetTransparency(int transparency);
public:
    void SetAlwaysOnTop();
protected:
    void SetMousePenetrate();
    POINT CalculateWindowMoveOffset(CRect rect, bool screen_changed);
    void CheckWindowPos(bool screen_changed = false);
    void GetScreenSize();

    void AutoSelect();
    //void UpdateConnections();
    void IniConnection();

    MIB_IFROW GetConnectIfTable(int connection_index);
    NetWorkConection GetConnection(int connection_index);

    void IniConnectionMenu(CMenu* pMenu);
    void IniTaskBarConnectionMenu();
    void SetConnectionMenuState(CMenu* pMenu);

    void CloseTaskBarWnd();
    void OpenTaskBarWnd();

    void AddNotifyIcon();
    void DeleteNotifyIcon();
public:
    void ShowNotifyTip(const wchar_t* title, const wchar_t* message);
protected:
    void UpdateNotifyIconTip();

    void SaveHistoryTraffic();
    void SaveHistoryTrafficFull();
    void LoadHistoryTraffic();
    void BackupHistoryTrafficFile();

    void _OnOptions(int tab, CWnd* pParent);

    void ApplySettings(COptionsDlg& optionsDlg);

    void SetItemPosition();
    bool LoadSkinLayout();

    void LoadBackGroundImage();
    void SetTextFont();

public:
    bool IsTaskbarWndValid() const;
protected:

    void TaskbarShowHideItem(DisplayItem type);

    void CheckClickedItem(CPoint point);

    void ApplySkin(int skin_index);

public:
    //void ApplySettings();
    bool IsTemperatureNeeded() const;

protected:
    virtual BOOL OnInitDialog();
    //  afx_msg void OnPaint();
    afx_msg HCURSOR OnQueryDragIcon();
    DECLARE_MESSAGE_MAP()
public:
    //  afx_msg LRESULT OnNcHitTest(CPoint point);
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    //  afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnRButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnNetworkInfo();
    afx_msg void OnAlwaysOnTop();
    afx_msg void OnTransparency100();
    afx_msg void OnTransparency80();
    afx_msg void OnTransparency60();
    afx_msg void OnTransparency40();
    afx_msg void OnClose();
    virtual BOOL OnCommand(WPARAM wParam, LPARAM lParam);
    afx_msg void OnInitMenu(CMenu* pMenu);
    virtual BOOL PreTranslateMessage(MSG* pMsg);
    afx_msg void OnLockWindowPos();
    afx_msg void OnMove(int x, int y);
protected:
    afx_msg LRESULT OnNotifyIcon(WPARAM wParam, LPARAM lParam);
public:
    afx_msg void OnShowNotifyIcon();
    afx_msg void OnDestroy();
    afx_msg void OnShowCpuMemory();
    afx_msg void OnMousePenetrate();
    //afx_msg void OnTextColor();
    afx_msg void OnShowTaskBarWnd();
    afx_msg void OnAppAbout();
    afx_msg void OnShowCpuMemory2();
    afx_msg void OnShowMainWnd();
    afx_msg void OnChangeSkin();
    afx_msg LRESULT OnTaskBarCreated(WPARAM wParam, LPARAM lParam);
    //afx_msg void OnSetFont();
    afx_msg void OnTrafficHistory();
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
    afx_msg void OnOptions();
    afx_msg void OnOptions2();
protected:
    afx_msg LRESULT OnExitmenuloop(WPARAM wParam, LPARAM lParam);
public:
    afx_msg void OnChangeNotifyIcon();
    afx_msg void OnAlowOutOfBorder();
    afx_msg void OnCheckUpdate();
protected:
    afx_msg LRESULT OnTaskbarMenuPopedUp(WPARAM wParam, LPARAM lParam);
public:
    afx_msg void OnShowNetSpeed();
    afx_msg BOOL OnQueryEndSession();
    afx_msg void OnPaint();
protected:
    afx_msg LRESULT OnDpichanged(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnTaskbarWndClosed(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnMonitorInfoUpdated(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnDisplaychange(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnReopenTaksbarWnd(WPARAM wParam, LPARAM lParam);
public:
    afx_msg void OnExitSizeMove();
    afx_msg void OnPluginManage();
    afx_msg void OnOpenTaskManager();
protected:
    afx_msg LRESULT OnSettingsApplied(WPARAM wParam, LPARAM lParam);
public:
    afx_msg void OnDisplaySettings();
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnRefreshConnectionList();
protected:
    afx_msg LRESULT OnTabletQuerysystemgesturestatus(WPARAM wParam, LPARAM lParam);
public:
    afx_msg void OnPluginOptions();
    afx_msg void OnPluginDetail();
    afx_msg void OnPluginOptionsTaksbar();
    afx_msg void OnPluginDetailTaksbar();
    afx_msg UINT OnPowerBroadcast(UINT nPowerEvent, LPARAM nEventData);
    afx_msg void OnColorizationColorChanged(DWORD dwColorizationColor, BOOL bOpacity);
};
