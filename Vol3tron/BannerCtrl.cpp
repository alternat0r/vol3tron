#include "pch.h"
#include "BannerCtrl.h"
#include "Resource.h"

BEGIN_MESSAGE_MAP(CBannerCtrl, CStatic)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_LBUTTONDOWN()
END_MESSAGE_MAP()

CBannerCtrl::CBannerCtrl()
{
	m_bitmap.LoadBitmap(IDB_BANNER);

	BITMAP bm = {};
	m_bitmap.GetBitmap(&bm);
	m_bitmapWidth = bm.bmWidth;
	m_bitmapHeight = bm.bmHeight;
}

void CBannerCtrl::PreSubclassWindow()
{
	CStatic::PreSubclassWindow();

	// The .rc template's height is only a DLU-converted approximation; pin
	// it to the bitmap's real pixel height so it's drawn 1:1, never
	// stretched (stretching even slightly is what made it look blurry).
	if (m_bitmapHeight > 0)
	{
		CRect rc;
		GetWindowRect(&rc);
		SetWindowPos(NULL, 0, 0, rc.Width(), m_bitmapHeight, SWP_NOMOVE | SWP_NOZORDER);
	}
}

BOOL CBannerCtrl::OnEraseBkgnd(CDC* /*pDC*/)
{
	// OnPaint always covers the full client rect itself (the bitmap plus a
	// solid-white fill for the rest), so erasing here first would just be
	// wasted, flicker-causing work.
	return TRUE;
}

void CBannerCtrl::OnPaint()
{
	CPaintDC dc(this);

	CRect rc;
	GetClientRect(&rc);

	int destWidth = m_bitmapWidth;
	if (destWidth > rc.Width())
		destWidth = rc.Width();

	if (destWidth > 0 && m_bitmapHeight > 0)
	{
		CDC memDC;
		memDC.CreateCompatibleDC(&dc);
		CBitmap* pOldBitmap = memDC.SelectObject(&m_bitmap);

		// Native size, 1:1 - no StretchBlt, so the logo/text stay crisp.
		dc.BitBlt(0, 0, destWidth, m_bitmapHeight, &memDC, 0, 0, SRCCOPY);

		memDC.SelectObject(pOldBitmap);
	}

	if (destWidth < rc.Width())
	{
		CRect fillRc(destWidth, 0, rc.Width(), rc.Height());
		dc.FillSolidRect(&fillRc, RGB(255, 255, 255));
	}
}

void CBannerCtrl::OnLButtonDown(UINT nFlags, CPoint point)
{
	// This control covers part of the dialog's own draggable blank area, so
	// clicks here never reach CVol3tronDlg::OnLButtonDown - forward the same
	// "move" system command directly to the parent (the main dialog).
	CWnd* pParent = GetParent();
	if (pParent != nullptr)
	{
		ReleaseCapture();
		pParent->SendMessage(WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);
		return;
	}

	CStatic::OnLButtonDown(nFlags, point);
}
