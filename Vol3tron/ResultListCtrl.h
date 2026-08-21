#pragma once

#include <afxcmn.h>

// The per-run results grid. Adds "copy to clipboard" on top of a stock
// CListCtrl: right-click a row for a "Copy Row" menu, or press Ctrl+C with a
// row selected - either copies the row as tab-separated text (headers
// excluded), matching what pasting a spreadsheet selection looks like, so it
// drops cleanly into a report, ticket, or another tool.
class CResultListCtrl : public CListCtrl
{
protected:
	afx_msg void OnRClick(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);

	DECLARE_MESSAGE_MAP()

private:
	CString BuildRowText(int row);
	void CopySelectedRows();
};
