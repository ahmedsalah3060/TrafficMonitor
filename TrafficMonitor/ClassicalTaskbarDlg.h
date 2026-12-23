#pragma once
#include "TaskBarDlg.h"
class CClassicalTaskbarDlg :
    public CTaskBarDlg
{
public:

private:
    virtual void AdjustTaskbarWndPos(bool force_adjust) override;
    void InitTaskbarWnd() override;
    void ResetTaskbarPos() override;
    virtual HWND GetParentHwnd() override;

private:
    CRect m_rcMinOri;
    int m_left_space{};
    int m_top_space{};
    HWND m_hBar;
    HWND m_hMin;
    CRect m_rcBar;
    CRect m_rcMin;

    int m_last_width;
    int m_last_height;

    void CheckTaskbarOnTopOrBottom() override;
};

