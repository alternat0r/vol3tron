#include "pch.h"
#include "Vol3tron.h"
#include "SettingsDlg.h"
#include <afxdlgs.h>

void AppSettings::Load()
{
	CWinApp* app = AfxGetApp();
	useVolExecutable = app->GetProfileInt(_T("Settings"), _T("UseVolExecutable"), 1) != 0;
	volExePath = app->GetProfileString(_T("Settings"), _T("VolExePath"), _T("vol.exe"));
	scriptPythonPath = app->GetProfileString(_T("Settings"), _T("ScriptPythonPath"), _T("python.exe"));
	volScriptPath = app->GetProfileString(_T("Settings"), _T("VolScriptPath"), _T(""));
	symbolPath = app->GetProfileString(_T("Settings"), _T("SymbolPath"), _T(""));
	extraGlobalArgs = app->GetProfileString(_T("Settings"), _T("ExtraGlobalArgs"), _T(""));
	pluginCatalogUrl = app->GetProfileString(_T("Settings"), _T("PluginCatalogUrl"), _T(""));
}

void AppSettings::Save() const
{
	CWinApp* app = AfxGetApp();
	app->WriteProfileInt(_T("Settings"), _T("UseVolExecutable"), useVolExecutable ? 1 : 0);
	app->WriteProfileString(_T("Settings"), _T("VolExePath"), volExePath);
	app->WriteProfileString(_T("Settings"), _T("ScriptPythonPath"), scriptPythonPath);
	app->WriteProfileString(_T("Settings"), _T("VolScriptPath"), volScriptPath);
	app->WriteProfileString(_T("Settings"), _T("SymbolPath"), symbolPath);
	app->WriteProfileString(_T("Settings"), _T("ExtraGlobalArgs"), extraGlobalArgs);
	app->WriteProfileString(_T("Settings"), _T("PluginCatalogUrl"), pluginCatalogUrl);
}

CSettingsDlg::CSettingsDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_SETTINGS_DIALOG, pParent)
	, m_invocationMode(0)
{
}

void CSettingsDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT_VOLEXE, m_volExePath);
	DDX_Text(pDX, IDC_EDIT_SCRIPT_PYTHON, m_scriptPythonPath);
	DDX_Text(pDX, IDC_EDIT_VOLSCRIPT, m_volScriptPath);
	DDX_Text(pDX, IDC_EDIT_SYMBOLPATH, m_symbolPath);
	DDX_Text(pDX, IDC_EDIT_EXTRAGLOBALARGS, m_extraGlobalArgs);
	DDX_Text(pDX, IDC_EDIT_CATALOG_URL, m_pluginCatalogUrl);
	DDX_Radio(pDX, IDC_RADIO_VOLEXE, m_invocationMode);
}

BEGIN_MESSAGE_MAP(CSettingsDlg, CDialogEx)
	ON_BN_CLICKED(IDC_BTN_BROWSE_VOLEXE, &CSettingsDlg::OnBnClickedBrowseVolexe)
	ON_BN_CLICKED(IDC_BTN_BROWSE_SCRIPT_PYTHON, &CSettingsDlg::OnBnClickedBrowseScriptPython)
	ON_BN_CLICKED(IDC_BTN_BROWSE_VOLSCRIPT, &CSettingsDlg::OnBnClickedBrowseVolscript)
	ON_BN_CLICKED(IDC_BTN_BROWSE_SYMBOLPATH, &CSettingsDlg::OnBnClickedBrowseSymbolpath)
END_MESSAGE_MAP()

BOOL CSettingsDlg::OnInitDialog()
{
	m_volExePath = m_settings.volExePath;
	m_scriptPythonPath = m_settings.scriptPythonPath;
	m_volScriptPath = m_settings.volScriptPath;
	m_symbolPath = m_settings.symbolPath;
	m_extraGlobalArgs = m_settings.extraGlobalArgs;
	m_pluginCatalogUrl = m_settings.pluginCatalogUrl;
	m_invocationMode = m_settings.useVolExecutable ? 0 : 1;

	CDialogEx::OnInitDialog();

	return TRUE;
}

void CSettingsDlg::OnOK()
{
	UpdateData(TRUE);

	m_settings.volExePath = m_volExePath;
	m_settings.scriptPythonPath = m_scriptPythonPath;
	m_settings.volScriptPath = m_volScriptPath;
	m_settings.symbolPath = m_symbolPath;
	m_settings.extraGlobalArgs = m_extraGlobalArgs;
	m_settings.pluginCatalogUrl = m_pluginCatalogUrl;
	m_settings.useVolExecutable = (m_invocationMode == 0);

	CDialogEx::OnOK();
}

void CSettingsDlg::OnBnClickedBrowseVolexe()
{
	CFileDialog dlg(TRUE, _T("exe"), m_volExePath,
		OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
		_T("Executable Files (*.exe)|*.exe|All Files (*.*)|*.*||"), this);
	if (dlg.DoModal() == IDOK)
	{
		m_volExePath = dlg.GetPathName();
		UpdateData(FALSE);
	}
}

void CSettingsDlg::OnBnClickedBrowseScriptPython()
{
	CFileDialog dlg(TRUE, _T("exe"), m_scriptPythonPath,
		OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
		_T("Executable Files (*.exe)|*.exe|All Files (*.*)|*.*||"), this);
	if (dlg.DoModal() == IDOK)
	{
		m_scriptPythonPath = dlg.GetPathName();
		UpdateData(FALSE);
	}
}

void CSettingsDlg::OnBnClickedBrowseVolscript()
{
	CFileDialog dlg(TRUE, _T("py"), m_volScriptPath,
		OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
		_T("Python Files (*.py)|*.py|All Files (*.*)|*.*||"), this);
	if (dlg.DoModal() == IDOK)
	{
		m_volScriptPath = dlg.GetPathName();
		UpdateData(FALSE);
	}
}

void CSettingsDlg::OnBnClickedBrowseSymbolpath()
{
	CFolderPickerDialog dlg(m_symbolPath, OFN_FILEMUSTEXIST, this);
	if (dlg.DoModal() == IDOK)
	{
		m_symbolPath = dlg.GetPathName();
		UpdateData(FALSE);
	}
}
