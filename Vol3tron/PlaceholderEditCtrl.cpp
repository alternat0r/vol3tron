#include "pch.h"
#include "PlaceholderEditCtrl.h"

BEGIN_MESSAGE_MAP(CPlaceholderEditCtrl, CEdit)
	ON_WM_PAINT()
END_MESSAGE_MAP()

void CPlaceholderEditCtrl::OnPaint()
{
	Default(); // The real Edit control paints itself (border, text, caret) first.

	if (!m_placeholder.IsEmpty() && GetWindowTextLength() == 0)
	{
		CClientDC dc(this);
		CRect rc;
		GetClientRect(&rc);
		rc.DeflateRect(2, 1);

		CFont* pFont = GetFont();
		CFont* pOldFont = pFont != nullptr ? dc.SelectObject(pFont) : nullptr;
		COLORREF oldColor = dc.SetTextColor(GetSysColor(COLOR_GRAYTEXT));
		int oldBkMode = dc.SetBkMode(TRANSPARENT);

		dc.DrawText(m_placeholder, rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

		dc.SetBkMode(oldBkMode);
		dc.SetTextColor(oldColor);
		if (pOldFont != nullptr)
			dc.SelectObject(pOldFont);
	}
}
