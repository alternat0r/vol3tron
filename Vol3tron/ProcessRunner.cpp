#include "pch.h"
#include "ProcessRunner.h"

#include <map>
#include <set>
#include <mutex>
#include <memory>
#include <algorithm>

namespace
{
	std::mutex& GetMutex()
	{
		static std::mutex m;
		return m;
	}

	std::map<int, HANDLE>& GetRunningProcesses()
	{
		static std::map<int, HANDLE> m;
		return m;
	}

	std::set<int>& GetCancelledRunIds()
	{
		static std::set<int> s;
		return s;
	}

	CString Utf8ToCString(const CStringA& utf8)
	{
		if (utf8.IsEmpty())
			return CString();

		int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, utf8.GetLength(), NULL, 0);
		if (wlen <= 0)
			return CString();

		CString result;
		LPWSTR buf = result.GetBuffer(wlen);
		MultiByteToWideChar(CP_UTF8, 0, utf8, utf8.GetLength(), buf, wlen);
		result.ReleaseBuffer(wlen);
		return result;
	}

	void DrainPipeOnce(HANDLE hRead, CStringA& acc, bool& gotData)
	{
		DWORD avail = 0;
		if (PeekNamedPipe(hRead, NULL, 0, NULL, &avail, NULL) && avail > 0)
		{
			BYTE buf[8192];
			DWORD toRead = std::min<DWORD>(avail, sizeof(buf));
			DWORD read = 0;
			if (ReadFile(hRead, buf, toRead, &read, NULL) && read > 0)
			{
				acc.Append(reinterpret_cast<char*>(buf), read);
				gotData = true;
			}
		}
	}
}

void CProcessRunner::Run(CWnd* notifyWnd, int runId, const CString& commandLine)
{
	ThreadParams* params = new ThreadParams();
	params->notifyWnd = notifyWnd->GetSafeHwnd();
	params->runId = runId;
	params->commandLine = commandLine;

	AfxBeginThread(ThreadProc, params);
}

void CProcessRunner::Cancel(int runId)
{
	std::lock_guard<std::mutex> lock(GetMutex());
	auto it = GetRunningProcesses().find(runId);
	if (it != GetRunningProcesses().end())
	{
		TerminateProcess(it->second, 1);
	}
	GetCancelledRunIds().insert(runId);
}

UINT CProcessRunner::ThreadProc(LPVOID pParam)
{
	std::unique_ptr<ThreadParams> params(static_cast<ThreadParams*>(pParam));

	Result* result = new Result();
	result->runId = params->runId;

	SECURITY_ATTRIBUTES sa = {};
	sa.nLength = sizeof(sa);
	sa.bInheritHandle = TRUE;
	sa.lpSecurityDescriptor = NULL;

	HANDLE hOutRead = NULL, hOutWrite = NULL;
	HANDLE hErrRead = NULL, hErrWrite = NULL;

	if (!CreatePipe(&hOutRead, &hOutWrite, &sa, 0) ||
		!SetHandleInformation(hOutRead, HANDLE_FLAG_INHERIT, 0))
	{
		result->launchFailed = true;
		result->launchError = _T("Failed to create stdout pipe.");
		::PostMessage(params->notifyWnd, WM_RUN_COMPLETE, (WPARAM)params->runId, (LPARAM)result);
		return 1;
	}

	if (!CreatePipe(&hErrRead, &hErrWrite, &sa, 0) ||
		!SetHandleInformation(hErrRead, HANDLE_FLAG_INHERIT, 0))
	{
		result->launchFailed = true;
		result->launchError = _T("Failed to create stderr pipe.");
		CloseHandle(hOutRead);
		CloseHandle(hOutWrite);
		::PostMessage(params->notifyWnd, WM_RUN_COMPLETE, (WPARAM)params->runId, (LPARAM)result);
		return 1;
	}

	HANDLE hNul = CreateFile(_T("NUL"), GENERIC_READ, FILE_SHARE_READ, &sa,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	STARTUPINFO si = {};
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
	si.wShowWindow = SW_HIDE;
	si.hStdOutput = hOutWrite;
	si.hStdError = hErrWrite;
	si.hStdInput = hNul;

	PROCESS_INFORMATION pi = {};

	// Force UTF-8 stdout/stderr so plugin output survives round-tripping
	// through the pipe regardless of the child's default console codepage.
	SetEnvironmentVariable(_T("PYTHONIOENCODING"), _T("utf-8"));

	CString mutableCmd = params->commandLine;
	LPWSTR cmdBuf = mutableCmd.GetBuffer(mutableCmd.GetLength() + 1);
	BOOL created = CreateProcess(NULL, cmdBuf, NULL, NULL, TRUE,
		CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
	mutableCmd.ReleaseBuffer();

	CloseHandle(hOutWrite);
	CloseHandle(hErrWrite);
	if (hNul != NULL && hNul != INVALID_HANDLE_VALUE)
		CloseHandle(hNul);

	if (!created)
	{
		DWORD err = GetLastError();
		LPWSTR msgBuf = NULL;
		FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			NULL, err, 0, (LPWSTR)&msgBuf, 0, NULL);

		result->launchFailed = true;
		result->launchError.Format(_T("Failed to launch process (error %lu): %s"), err,
			msgBuf ? msgBuf : _T(""));
		if (msgBuf)
			LocalFree(msgBuf);

		CloseHandle(hOutRead);
		CloseHandle(hErrRead);
		::PostMessage(params->notifyWnd, WM_RUN_COMPLETE, (WPARAM)params->runId, (LPARAM)result);
		return 1;
	}

	CloseHandle(pi.hThread);

	{
		std::lock_guard<std::mutex> lock(GetMutex());
		GetRunningProcesses()[params->runId] = pi.hProcess;
	}

	CStringA outAcc, errAcc;

	for (;;)
	{
		bool gotData = false;
		DrainPipeOnce(hOutRead, outAcc, gotData);
		DrainPipeOnce(hErrRead, errAcc, gotData);

		if (gotData)
			continue;

		DWORD wait = WaitForSingleObject(pi.hProcess, 20);
		if (wait == WAIT_OBJECT_0)
		{
			bool more = true;
			while (more)
			{
				more = false;
				DrainPipeOnce(hOutRead, outAcc, more);
				bool moreErr = false;
				DrainPipeOnce(hErrRead, errAcc, moreErr);
				more = more || moreErr;
			}
			break;
		}
	}

	DWORD exitCode = 0;
	GetExitCodeProcess(pi.hProcess, &exitCode);

	{
		std::lock_guard<std::mutex> lock(GetMutex());
		GetRunningProcesses().erase(params->runId);
		auto it = GetCancelledRunIds().find(params->runId);
		if (it != GetCancelledRunIds().end())
		{
			result->cancelled = true;
			GetCancelledRunIds().erase(it);
		}
	}

	CloseHandle(pi.hProcess);
	CloseHandle(hOutRead);
	CloseHandle(hErrRead);

	result->exitCode = exitCode;
	result->stdOut = Utf8ToCString(outAcc);
	result->stdErr = Utf8ToCString(errAcc);

	::PostMessage(params->notifyWnd, WM_RUN_COMPLETE, (WPARAM)params->runId, (LPARAM)result);
	return 0;
}
