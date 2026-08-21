#pragma once

#include <afxwin.h>
#include <afxstr.h>

// Thin wrapper around the Win32 clipboard API for plain-text copy actions
// (e.g. copying a results-grid row) - no MFC helper covers this directly.
namespace ClipboardUtil
{
	// Copies text to the system clipboard as CF_UNICODETEXT. pWnd only needs
	// to be a valid window to own the clipboard while writing to it; it need
	// not be related to the text's content. Returns false if the clipboard
	// couldn't be opened or the copy failed - callers treat this as a
	// best-effort convenience action, not something worth failing loudly over.
	bool CopyText(CWnd* pWnd, const CString& text);
}
