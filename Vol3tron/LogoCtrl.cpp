#include "pch.h"
#include "LogoCtrl.h"
#include "Resource.h"

#pragma comment(lib, "msimg32.lib")

BEGIN_MESSAGE_MAP(CLogoCtrl, CStatic)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

CLogoCtrl::CLogoCtrl()
	: m_hBitmap(nullptr), m_bitmapWidth(0), m_bitmapHeight(0)
{
	// LR_CREATEDIBSECTION preserves the resource's raw 32bpp pixel bytes
	// (including the premultiplied alpha channel baked in at build time)
	// exactly as stored, rather than converting to the display's device
	// format the way LoadBitmap would - AlphaBlend needs those exact bytes.
	m_hBitmap = (HBITMAP)::LoadImage(AfxGetResourceHandle(), MAKEINTRESOURCE(IDB_LOGO),
		IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
	if (m_hBitmap != nullptr)
	{
		BITMAP bmp = {};
		::GetObject(m_hBitmap, sizeof(bmp), &bmp);
		m_bitmapWidth = bmp.bmWidth;
		m_bitmapHeight = bmp.bmHeight;
	}
}

CLogoCtrl::~CLogoCtrl()
{
	if (m_hBitmap != nullptr)
		::DeleteObject(m_hBitmap);
}

void CLogoCtrl::PreSubclassWindow()
{
	CStatic::PreSubclassWindow();

	if (m_bitmapWidth > 0 && m_bitmapHeight > 0)
	{
		SetWindowPos(NULL, 0, 0, m_bitmapWidth, m_bitmapHeight,
			SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	}
}

BOOL CLogoCtrl::OnEraseBkgnd(CDC* /*pDC*/)
{
	// OnPaint covers the whole control via AlphaBlend every time - erasing
	// first would just flicker for nothing.
	return TRUE;
}

void CLogoCtrl::OnPaint()
{
	CPaintDC dc(this);
	if (m_hBitmap == nullptr)
		return;

	CDC memDC;
	memDC.CreateCompatibleDC(&dc);
	HBITMAP hOldBitmap = (HBITMAP)::SelectObject(memDC.GetSafeHdc(), m_hBitmap);

	BLENDFUNCTION bf = {};
	bf.BlendOp = AC_SRC_OVER;
	bf.SourceConstantAlpha = 255;
	bf.AlphaFormat = AC_SRC_ALPHA; // per-pixel alpha, premultiplied source

	::AlphaBlend(dc.GetSafeHdc(), 0, 0, m_bitmapWidth, m_bitmapHeight,
		memDC.GetSafeHdc(), 0, 0, m_bitmapWidth, m_bitmapHeight, bf);

	::SelectObject(memDC.GetSafeHdc(), hOldBitmap);
}
