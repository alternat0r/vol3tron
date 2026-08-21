#pragma once
#include <afxwin.h>

// Static control that paints a 32bpp bitmap resource with real per-pixel
// alpha via AlphaBlend, so it composites correctly onto whatever the
// dialog's actual background color is - unlike CBannerCtrl, which just
// carries its own opaque white fill because the banner art has no
// transparency to begin with.
class CLogoCtrl : public CStatic
{
public:
	CLogoCtrl();
	virtual ~CLogoCtrl();

protected:
	virtual void PreSubclassWindow();
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	DECLARE_MESSAGE_MAP()

private:
	HBITMAP m_hBitmap;
	int m_bitmapWidth;
	int m_bitmapHeight;
};
