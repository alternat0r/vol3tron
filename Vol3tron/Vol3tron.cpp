#include "pch.h"
#include "Vol3tron.h"
#include "Vol3tronDlg.h"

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
	icc.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES;
	InitCommonControlsEx(&icc);

	SetRegistryKey(_T("Vol3tron"));

	CVol3tronDlg dlg;
	m_pMainWnd = &dlg;
	dlg.DoModal();

	return FALSE;
}
