#pragma once

#include <afxcmn.h>

class CVol3tronDlg;

// The per-run results grid. Adds two things on top of a stock CListCtrl,
// both via right-click (or Ctrl+C for the first):
//  - "Copy Row": copies the row as tab-separated text (headers excluded),
//    matching what pasting a spreadsheet selection looks like.
//  - "Dump Process": shown only when this tab's columns include a "PID"
//    column (pslist, psscan, cmdline, netscan, ... all have one) - lets the
//    user pick a folder and runs windows.pslist.PsList --pid <pid> --dump
//    for the row's PID, regardless of which plugin actually produced it.
class CResultListCtrl : public CListCtrl
{
public:
	// Set once, right after Create(), so a dump request can be handed off to
	// the dialog that actually knows how to run Volatility. Not owned.
	void SetOwnerDialog(CVol3tronDlg* pOwner) { m_pOwnerDlg = pOwner; }

protected:
	afx_msg void OnRClick(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);

	DECLARE_MESSAGE_MAP()

private:
	CString BuildRowText(int row);
	void CopySelectedRows();
	int FindPidColumn();

	CVol3tronDlg* m_pOwnerDlg = nullptr;
};
