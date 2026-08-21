#include "pch.h"
#include "ResultListCtrl.h"
#include "ClipboardUtil.h"

BEGIN_MESSAGE_MAP(CResultListCtrl, CListCtrl)
	ON_NOTIFY_REFLECT(NM_RCLICK, &CResultListCtrl::OnRClick)
	ON_WM_KEYDOWN()
END_MESSAGE_MAP()

CString CResultListCtrl::BuildRowText(int row)
{
	CString out;
	int colCount = GetHeaderCtrl()->GetItemCount();
	for (int c = 0; c < colCount; ++c)
	{
		if (c > 0)
			out += _T("\t");
		out += GetItemText(row, c);
	}
	return out;
}

void CResultListCtrl::CopySelectedRows()
{
	CString allText;
	int index = -1;
	bool first = true;
	while ((index = GetNextItem(index, LVNI_SELECTED)) != -1)
	{
		if (!first)
			allText += _T("\r\n");
		allText += BuildRowText(index);
		first = false;
	}

	if (!allText.IsEmpty())
		ClipboardUtil::CopyText(this, allText);
}

void CResultListCtrl::OnRClick(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pIA = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);

	if (pIA->iItem >= 0)
	{
		// Right-clicking a row selects it first (deselecting any other),
		// matching common list-view UX, so "Copy Row" always acts on the row
		// actually under the cursor rather than a stale selection.
		for (int i = 0; i < GetItemCount(); ++i)
			SetItemState(i, 0, LVIS_SELECTED);
		SetItemState(pIA->iItem, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	}

	if (GetSelectedCount() > 0)
	{
		CPoint screenPt;
		GetCursorPos(&screenPt);

		CMenu menu;
		menu.CreatePopupMenu();
		menu.AppendMenu(MF_STRING, 1, _T("Copy Row\tCtrl+C"));
		int cmd = menu.TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, screenPt.x, screenPt.y, this);
		if (cmd == 1)
			CopySelectedRows();
	}

	*pResult = 0;
}

void CResultListCtrl::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (nChar == 'C' && (GetKeyState(VK_CONTROL) & 0x8000) != 0)
	{
		CopySelectedRows();
		return;
	}

	CListCtrl::OnKeyDown(nChar, nRepCnt, nFlags);
}
