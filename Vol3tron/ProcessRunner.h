#pragma once

// Launches a Volatility 3 invocation as a child process on a worker thread,
// captures stdout/stderr without blocking the UI thread, and posts the
// captured output back to a notification window when the process exits.
class CProcessRunner
{
public:
	static const UINT WM_RUN_COMPLETE = WM_APP + 100;

	struct Result
	{
		int runId = 0;
		CString stdOut;
		CString stdErr;
		DWORD exitCode = 0;
		bool cancelled = false;
		bool launchFailed = false;
		CString launchError;
	};

	// Starts commandLine asynchronously. When it finishes, a WM_RUN_COMPLETE
	// message is posted to notifyWnd with wParam = runId and lParam = a
	// heap-allocated Result* that the receiver must delete.
	static void Run(CWnd* notifyWnd, int runId, const CString& commandLine);

	// Terminates a run started with Run(), if it is still active. Safe to
	// call after the run has already finished (becomes a no-op).
	static void Cancel(int runId);

private:
	struct ThreadParams
	{
		HWND notifyWnd;
		int runId;
		CString commandLine;
	};

	static UINT ThreadProc(LPVOID pParam);
};
