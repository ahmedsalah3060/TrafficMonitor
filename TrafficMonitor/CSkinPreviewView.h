#pragma once
#include "DrawCommon.h"
#include "SkinFile.h"




class CSkinPreviewView : public CScrollView
{
	DECLARE_DYNCREATE(CSkinPreviewView)

protected:
	CSkinPreviewView();
	virtual ~CSkinPreviewView();

public:
//#ifdef _DEBUG
//	virtual void AssertValid() const;
//#ifndef _WIN32_WCE
//	virtual void Dump(CDumpContext& dc) const;
//#endif
//#endif

public:
	void InitialUpdate();
	void SetSize(int width, int hight);
	void SetSkinData(CSkinFile* skin_data) { m_skin_data = skin_data; }

protected:
	CSize m_size;
	CPoint m_start_point;

    CSkinFile* m_skin_data;

protected:
	virtual void OnDraw(CDC* pDC);
	virtual void OnInitialUpdate();

	DECLARE_MESSAGE_MAP()
};


