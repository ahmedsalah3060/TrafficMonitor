#pragma once
#include "TaskBarDlg.h"
class CWin11TaskbarDlg :
    public CTaskBarDlg
{
public:

private:
    void InitTaskbarWnd() override;
    virtual void AdjustTaskbarWndPos(bool force_adjust) override;
    void ResetTaskbarPos() override;
    virtual HWND GetParentHwnd() override;

    HWND m_hNotify;
    HWND m_hStart;
    CRect m_rcNotify;
    CRect m_rcStart;
    int m_last_notify_width{};
    int m_last_start_pos{};

    void CheckTaskbarOnTopOrBottom() override;

};

