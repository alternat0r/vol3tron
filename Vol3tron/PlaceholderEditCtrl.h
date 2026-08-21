#pragma once
#include <afxwin.h>

// A read-only-friendly stand-in for EM_SETCUEBANNER: Win32's native cue
// banner never draws once ES_READONLY is set - confirmed by direct testing,
// including toggling read-only off just long enough to call
// EM_SETCUEBANNER and back on, which doesn't help either (the suppression
// is checked at paint time, not at set time). So this repaints its own
// placeholder text on top whenever the field is empty, regardless of the
// read-only style.
class CPlaceholderEditCtrl : public CEdit
{
public:
	void SetPlaceholderText(const CString& text) { m_placeholder = text; }

protected:
	afx_msg void OnPaint();
	DECLARE_MESSAGE_MAP()

private:
	CString m_placeholder;
};
