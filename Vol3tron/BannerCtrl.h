#pragma once

#include <afxwin.h>

// Draws the Vol3tron header banner (res\banner.bmp, embedded as IDB_BANNER)
// at its exact native pixel size - never stretched, so it stays crisp rather
// than blurry - anchored to the left, with whatever width remains to the
// right filled with the banner's own white background so the header still
// looks like one continuous banner no matter how wide the window gets.
// Also draggable, like the rest of the dialog's blank areas: this control
// covers part of that area, so it needs its own drag handling to match.
class CBannerCtrl : public CStatic
{
public:
	CBannerCtrl();

protected:
	virtual void PreSubclassWindow();

	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);

	DECLARE_MESSAGE_MAP()

private:
	CBitmap m_bitmap;
	int m_bitmapWidth = 0;
	int m_bitmapHeight = 0;
};
