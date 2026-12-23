#pragma once
#include "Common.h"
#include "afxwin.h"
#include "DrawCommon.h"
#include "TaskBarDlgDrawCommon.h"
#include "TrafficMonitor.h"
#include "IniHelper.h"
#include "CommonData.h"
#include "TaskbarItemOrderHelper.h"
#include "SupportedRenderEnums.h"
#include <list>

#define TASKBAR_WND_HEIGHT DPI(32)
#define WM_TASKBAR_MENU_POPED_UP (WM_USER + 1004)
#define TASKBAR_GRAPH_STEP 5

class CTaskBarDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CTaskBarDlg)

public:
    CTaskBarDlg(CWnd* pParent = NULL);
    virtual ~CTaskBarDlg();

    CToolTipCtrl m_tool_tips;

    void ShowInfo(CDC* pDC);
    void TryDrawStatusBar(IDrawCommon& drawer, const CRect& rect_bar, int usage_percent);

    void TryDrawGraph(IDrawCommon& drawer, const CRect& value_rect, CommonDisplayItem item_type);

    bool AdjustWindowPos(bool force_adjust = false);
    void ApplyWindowTransparentColor();

    //bool IsTaskbarChanged();

    void WidthChanged();

    const CRect& GetRectForDpiCheck() const;

    UINT GetDPI() const;
    void SetDPI(UINT dpi);
    UINT DPI(UINT pixel) const;
    int DPI(int pixel) const;
    LONG DPI(LONG pixel) const;
    void DPI(CRect& rect) const;

    // template <class HanlderFunc>
    // CheckWindowMonitorDPIAndHandle(CTaskBarDlg& ref_taskbar_window, HanlderFunc handler)
    static class ClassCheckWindowMonitorDPIAndHandle
    {
    public:
        template <class HandlerFunc>
        void operator()(CTaskBarDlg& ref_taskbar_window, HandlerFunc handler)
        {
            bool rtn = theApp.DPIFromRect(ref_taskbar_window.GetRectForDpiCheck(), &dpi_x, &dpi_y);
            if (rtn && (dpi_x != buffered_dpi_x || dpi_y != buffered_dpi_y))
            {
                buffered_dpi_x = dpi_x;
                buffered_dpi_y = dpi_y;
                handler(dpi_x, dpi_y);
            }
        }

    private:
        static UINT buffered_dpi_x, buffered_dpi_y;
        static UINT dpi_x, dpi_y;
    } CheckWindowMonitorDPIAndHandle;

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_TASK_BAR_DIALOG };
#endif

protected:
    virtual void InitTaskbarWnd() = 0;
    virtual void AdjustTaskbarWndPos(bool force_adjust) = 0;
    virtual void ResetTaskbarPos() = 0;
    virtual void CheckTaskbarOnTopOrBottom() = 0;
    virtual HWND GetParentHwnd() = 0;

    virtual void DoDataExchange(CDataExchange* pDX);

    HWND m_hTaskbar;
    CRect m_rcTaskbar;
    CRect m_rect;
    int m_window_width{};
    int m_window_height{};
    CSupportedRenderEnums m_supported_render_enums{};
    DefaultCLazyConstructableWithInitializer<
        CTaskBarDlgDrawCommonWindowSupport,
        CTaskBarDlgDrawCommonSupport&>
        m_taskbar_draw_common_window_support{[]() -> std::tuple<CTaskBarDlgDrawCommonSupport&>
                                             { return {theApp.m_d2d_taskbar_draw_common_support.Get()}; }};
    DefaultCLazyConstructableWithInitializer<
        CD2D1DeviceContextWindowSupport,
        CTaskBarDlgDrawCommonSupport&>
        m_d2d1_device_context_support{[]() -> std::tuple<CTaskBarDlgDrawCommonSupport&>
                                      { return {theApp.m_d2d_taskbar_draw_common_support.Get()}; }};

    struct ItemWidth
    {
        int label_width{};
        int value_width{};

        int TotalWidth() const
        {
            return label_width + value_width;
        }

        int MaxWidth() const
        {
            return max(label_width, value_width);
        }
    };

    struct ItemWidthInfo : public CommonDisplayItem
    {
        ItemWidth item_width;
        bool is_double_line{};

        ItemWidthInfo()
        {}

        ItemWidthInfo(const CommonDisplayItem& item)
            : CommonDisplayItem(item)
        {}
    };

    std::vector<ItemWidthInfo> m_item_widths;
    std::map<CommonDisplayItem, CRect> m_item_rects;
    CommonDisplayItem m_clicked_item;

    std::map<CommonDisplayItem, std::list<int>> m_map_history_data;
    std::map<CommonDisplayItem, int> m_history_data_count;

    bool m_connot_insert_to_task_bar{ false };
    bool m_taskbar_on_top_or_bottom{ true };
    int m_error_code{};
    bool m_menu_popuped{ false };
    bool m_is_secondary_display{ false };
    bool m_is_width_changed{ false };

    UINT m_taskbar_dpi{};

    CFont m_font;

    CDC* m_pDC{};

    HWND FindTaskbarHandle(bool& is_scendary_display);
    CString GetMouseTipsInfo();

    void AddHisToList(CommonDisplayItem item_type, int current_usage_percent);

    int CalculateNetspeedPercent(unsigned __int64 net_speed);

    bool CheckClickedItem(CPoint point);

    void DrawDisplayItem(IDrawCommon& drawer, DisplayItem type, CRect rect, int label_width, bool vertical = false);

    void DrawPluginItem(IDrawCommon& drawer, IPluginItem* item, CRect rect, int label_width, bool vertical = false);

    void MoveWindow(CRect rect);

public:
    static void DisableRenderFeatureIfNecessary(CSupportedRenderEnums& ref_supported_render_enums);
    void SetTextFont();
    void ApplySettings();
    void CalculateWindowSize();

    void SetToolTipsTopMost();
    void UpdateToolTips();

    bool GetCannotInsertToTaskBar() const { return m_connot_insert_to_task_bar; }
    int GetErrorCode() const { return m_error_code; }
    bool IsTasksbarOnTopOrBottom() const { return m_taskbar_on_top_or_bottom; }

    static bool IsItemShow(DisplayItem item);
    static bool IsShowCpuMemory();
    static bool IsShowNetSpeed();

    CommonDisplayItem GetClickedItem() const { return m_clicked_item; }

    static bool IsTaskbarCloseToIconEnable(bool taskbar_wnd_on_left);

    DECLARE_MESSAGE_MAP()

public:
    virtual BOOL OnInitDialog();
    virtual void OnCancel();
    afx_msg void OnRButtonUp(UINT nFlags, CPoint point);
    //afx_msg void OnSetBackgroundColor();
    //afx_msg void OnSetTextColor();
    afx_msg void OnInitMenu(CMenu* pMenu);
    virtual BOOL PreTranslateMessage(MSG* pMsg);
    //afx_msg void OnSetFont();
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    virtual BOOL OnCommand(WPARAM wParam, LPARAM lParam);
    afx_msg void OnPaint();
    afx_msg void OnClose();
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
protected:
    afx_msg LRESULT OnExitmenuloop(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnTabletQuerysystemgesturestatus(WPARAM wParam, LPARAM lParam);
public:
    afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
};
