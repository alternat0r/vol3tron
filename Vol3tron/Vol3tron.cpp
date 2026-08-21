#include "pch.h"
#include "Vol3tron.h"
#include "Vol3tronDlg.h"

// Without this, Windows loads the legacy v5 comctl32.dll for this process
// (no manifest elsewhere in the project requests v6), which silently drops
// PBS_MARQUEE support entirely - the progress bar shows but its marquee
// segment never animates. This merges into the linker's own auto-generated
// manifest (already emitted for dpiAware/trustInfo) rather than requiring a
// hand-authored manifest resource.
#pragma comment(linker, \
	"\"/manifestdependency:type='win32' " \
	"name='Microsoft.Windows.Common-Controls' " \
	"version='6.0.0.0' " \
	"processorArchitecture='*' " \
	"publicKeyToken='6595b64144ccf1df' " \
	"language='*'\"")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CVol3tronApp, CWinApp)
END_MESSAGE_MAP()

CVol3tronApp::CVol3tronApp()
{
}

CVol3tronApp theApp;

BOOL CVol3tronApp::InitInstance()
{
	CWinApp::InitInstance();

	INITCOMMONCONTROLSEX icc;
	icc.dwSize = sizeof(icc);
	icc.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_PROGRESS_CLASS;
	InitCommonControlsEx(&icc);

	SetRegistryKey(_T("Vol3tron"));

	CVol3tronDlg dlg;
	m_pMainWnd = &dlg;
	dlg.DoModal();

	return FALSE;
}
