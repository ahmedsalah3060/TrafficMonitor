#pragma once
#include "afxwin.h"
class CStaticEx :
	public CStatic
{
public:
	CStaticEx();
	~CStaticEx();

	enum Alignment
	{
		LEFT,
		RIGHT,
		CENTER,
	};

public:
	void SetWindowTextEx(LPCTSTR lpszString, Alignment align = Alignment::LEFT);
	void SetTextColor(COLORREF textColor);
	void SetBackColor(COLORREF back_color);
	CString GetString() const;

protected:
	bool m_color_text{ false };
	COLORREF m_text_color;
	COLORREF m_back_color;
	CString m_text;
	Alignment m_align{};
	bool m_draw_background_color{ false };

protected:
	virtual LRESULT DefWindowProc(UINT message, WPARAM wParam, LPARAM lParam);
public:
	DECLARE_MESSAGE_MAP()
	afx_msg void OnPaint();
	virtual void PreSubclassWindow();
};

