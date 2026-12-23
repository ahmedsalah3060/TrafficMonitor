//

#include "pch.h"
#include "PluginDemo.h"
#include "OptionsDlg.h"
#include "afxdialogex.h"



IMPLEMENT_DYNAMIC(COptionsDlg, CDialog)

COptionsDlg::COptionsDlg(CWnd* pParent /*=nullptr*/)
	: CDialog(IDD_OPTIONS_DIALOG, pParent)
{

}

COptionsDlg::~COptionsDlg()
{
}

void COptionsDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
}


BEGIN_MESSAGE_MAP(COptionsDlg, CDialog)
    ON_BN_CLICKED(IDC_SHOW_SECOND_CHECK, &COptionsDlg::OnBnClickedShowSecondCheck)
END_MESSAGE_MAP()




BOOL COptionsDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    CheckDlgButton(IDC_SHOW_SECOND_CHECK, m_data.show_second);
    //CheckDlgButton(IDC_SHOW_LABEL_CHECK, m_data.show_label_text);

    return TRUE;  // return TRUE unless you set the focus to a control
}


void COptionsDlg::OnBnClickedShowSecondCheck()
{
    m_data.show_second = (IsDlgButtonChecked(IDC_SHOW_SECOND_CHECK) != 0);
}
