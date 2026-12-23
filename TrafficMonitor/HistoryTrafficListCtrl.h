#pragma once
#include "afxcmn.h"
#include "DrawCommon.h"
class CHistoryTrafficListCtrl :
	public CListCtrl
{
DECLARE_DYNAMIC(CHistoryTrafficListCtrl)
public:
	CHistoryTrafficListCtrl();
	~CHistoryTrafficListCtrl();

	void EnableDrawItemRange(bool draw = true) { m_draw_item_range = draw; }
	void SetDrawItemRangeRow(int row) { m_draw_item_range_row = row; }
	void SetDrawItemRangeData(int item, double range, COLORREF color);
	void SetDrawItemRangMargin(int margin) { m_margin = margin; }
	void SetDrawItemRangInLogScale(bool log_scale);

protected:
	struct ItemData
	{
		double data_value;
		COLORREF color;
	};
	bool m_draw_item_range{ false };
	int m_draw_item_range_row{};
	int m_margin{};
	vector<ItemData> m_item_rage_data;
	bool m_use_log_scale{ false };

	DECLARE_MESSAGE_MAP()
	afx_msg void OnNMCustomdraw(NMHDR *pNMHDR, LRESULT *pResult);
};

