#include "pch.h"
#include "HttpDownloader.h"

#include <wininet.h>
#include <memory>
#pragma comment(lib, "wininet.lib")

namespace
{
	// Generous but bounded, so a hung/slow server doesn't wedge the worker
	// thread (and, by extension, whatever dialog is waiting on the result)
	// forever.
	const DWORD kConnectTimeoutMs = 15000;
	const DWORD kDataTimeoutMs = 30000;
	const DWORD kMaxDownloadBytes = 20 * 1024 * 1024; // 20 MB is already generous for a single plugin file/catalog.
}

void CHttpDownloader::DownloadAsync(CWnd* notifyWnd, int requestId, const CString& url)
{
	ThreadParams* params = new ThreadParams();
	params->notifyWnd = notifyWnd->GetSafeHwnd();
	params->requestId = requestId;
	params->url = url;

	AfxBeginThread(ThreadProc, params);
}

UINT CHttpDownloader::ThreadProc(LPVOID pParam)
{
	std::unique_ptr<ThreadParams> params(static_cast<ThreadParams*>(pParam));

	Result* result = new Result();
	result->requestId = params->requestId;
	result->url = params->url;

	HINTERNET hInternet = InternetOpen(_T("Vol3tron/1.0"), INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
	if (hInternet == NULL)
	{
		result->errorMessage = _T("InternetOpen failed.");
		::PostMessage(params->notifyWnd, WM_DOWNLOAD_COMPLETE, (WPARAM)params->requestId, (LPARAM)result);
		return 1;
	}

	InternetSetOption(hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, (LPVOID)&kConnectTimeoutMs, sizeof(kConnectTimeoutMs));
	InternetSetOption(hInternet, INTERNET_OPTION_SEND_TIMEOUT, (LPVOID)&kDataTimeoutMs, sizeof(kDataTimeoutMs));
	InternetSetOption(hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, (LPVOID)&kDataTimeoutMs, sizeof(kDataTimeoutMs));

	HINTERNET hUrl = InternetOpenUrl(hInternet, params->url, NULL, 0,
		INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_UI, 0);
	if (hUrl == NULL)
	{
		DWORD err = GetLastError();
		result->errorMessage.Format(_T("Could not open URL (error %lu)."), err);
		InternetCloseHandle(hInternet);
		::PostMessage(params->notifyWnd, WM_DOWNLOAD_COMPLETE, (WPARAM)params->requestId, (LPARAM)result);
		return 1;
	}

	DWORD statusCode = 0;
	DWORD statusSize = sizeof(statusCode);
	HttpQueryInfo(hUrl, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &statusCode, &statusSize, NULL);
	result->httpStatus = statusCode;

	if (statusCode != 0 && statusCode != HTTP_STATUS_OK)
	{
		result->errorMessage.Format(_T("HTTP %lu."), statusCode);
		InternetCloseHandle(hUrl);
		InternetCloseHandle(hInternet);
		::PostMessage(params->notifyWnd, WM_DOWNLOAD_COMPLETE, (WPARAM)params->requestId, (LPARAM)result);
		return 1;
	}

	BYTE buf[8192];
	DWORD bytesRead = 0;
	bool readError = false;
	while (InternetReadFile(hUrl, buf, sizeof(buf), &bytesRead) && bytesRead > 0)
	{
		if (result->data.size() + bytesRead > kMaxDownloadBytes)
		{
			result->errorMessage = _T("Response exceeded the 20 MB download limit.");
			readError = true;
			break;
		}
		result->data.insert(result->data.end(), buf, buf + bytesRead);
	}

	InternetCloseHandle(hUrl);
	InternetCloseHandle(hInternet);

	if (!readError)
	{
		result->success = true;
	}

	::PostMessage(params->notifyWnd, WM_DOWNLOAD_COMPLETE, (WPARAM)params->requestId, (LPARAM)result);
	return 0;
}
