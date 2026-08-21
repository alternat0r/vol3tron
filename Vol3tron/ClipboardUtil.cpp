#include "pch.h"
#include "ClipboardUtil.h"

bool ClipboardUtil::CopyText(CWnd* pWnd, const CString& text)
{
	if (text.IsEmpty() || !pWnd->OpenClipboard())
		return false;

	EmptyClipboard();

	int len = text.GetLength();
	HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (static_cast<SIZE_T>(len) + 1) * sizeof(WCHAR));
	if (hMem == NULL)
	{
		CloseClipboard();
		return false;
	}

	LPWSTR dest = static_cast<LPWSTR>(GlobalLock(hMem));
	memcpy(dest, (LPCTSTR)text, static_cast<size_t>(len) * sizeof(WCHAR));
	dest[len] = L'\0';
	GlobalUnlock(hMem);

	if (SetClipboardData(CF_UNICODETEXT, hMem) == NULL)
	{
		GlobalFree(hMem);
		CloseClipboard();
		return false;
	}

	// The clipboard now owns hMem; it must not be freed here.
	CloseClipboard();
	return true;
}
