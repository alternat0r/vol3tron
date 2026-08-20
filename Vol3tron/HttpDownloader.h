#pragma once

#include <vector>

// Downloads a URL's raw bytes over HTTP(S) on a worker thread, so plugin
// catalog fetches and plugin downloads never block the UI. Mirrors
// CProcessRunner's async/PostMessage shape.
class CHttpDownloader
{
public:
	static const UINT WM_DOWNLOAD_COMPLETE = WM_APP + 200;

	struct Result
	{
		int requestId = 0;
		CString url;
		bool success = false;
		DWORD httpStatus = 0;
		CString errorMessage;
		std::vector<BYTE> data;
	};

	// Downloads url asynchronously. When it finishes, a WM_DOWNLOAD_COMPLETE
	// message is posted to notifyWnd with wParam = requestId and lParam = a
	// heap-allocated Result* that the receiver must delete.
	static void DownloadAsync(CWnd* notifyWnd, int requestId, const CString& url);

private:
	struct ThreadParams
	{
		HWND notifyWnd;
		int requestId;
		CString url;
	};

	static UINT ThreadProc(LPVOID pParam);
};
