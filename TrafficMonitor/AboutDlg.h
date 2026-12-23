#pragma once
#include "LinkStatic.h"
#include "BaseDialog.h"


class CAboutDlg : public CBaseDialog
{
public:
    CAboutDlg();

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_ABOUTBOX };
#endif

protected:
    CLinkStatic m_mail;
    CLinkStatic m_acknowledgement;
    CLinkStatic m_github;
    CLinkStatic m_gitee;
    CLinkStatic m_license;
    CToolTipCtrl m_tool_tip;
    CLinkStatic m_translator_static;
    CLinkStatic m_openhardwaremonitor_link;
    CLinkStatic m_tinyxml2_link;
    CLinkStatic m_musicplayer2_link;
    CLinkStatic m_simplenotepad_link;

    CBitmap m_about_pic;

    virtual void DoDataExchange(CDataExchange* pDX);
    CString GetDonateList();
    virtual CString GetDialogName() const override;
    virtual bool InitializeControls() override;
    CRect CalculatePicRect();

protected:
    DECLARE_MESSAGE_MAP()
public:
    virtual BOOL OnInitDialog();
    virtual BOOL PreTranslateMessage(MSG* pMsg);
    //  afx_msg void OnStnClickedStaticDonate();
protected:
    afx_msg LRESULT OnLinkClicked(WPARAM wParam, LPARAM lParam);
public:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
};
