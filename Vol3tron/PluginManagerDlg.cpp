#include "pch.h"
#include "Vol3tron.h"
#include "PluginManagerDlg.h"
#include "PluginCatalogDlg.h"

#include <algorithm>
#include <atlconv.h>
#include <shellapi.h>
#include <vector>
#pragma comment(lib, "shell32.lib")

namespace
{
	CString GuessPluginName(const CString& baseName)
	{
		CString guessedClass = baseName;
		if (!guessedClass.IsEmpty())
			guessedClass.SetAt(0, static_cast<TCHAR>(_totupper(guessedClass[0])));
		return baseName + _T(".") + guessedClass;
	}
}

CPluginManagerDlg::CPluginManagerDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_PLUGIN_MANAGER_DIALOG, pParent)
{
}

void CPluginManagerDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST_PLUGINS, m_listPlugins);
}

BEGIN_MESSAGE_MAP(CPluginManagerDlg, CDialogEx)
	ON_BN_CLICKED(IDC_BTN_IMPORT_LOCAL, &CPluginManagerDlg::OnBnClickedImportLocal)
	ON_BN_CLICKED(IDC_BTN_BROWSE_CATALOG, &CPluginManagerDlg::OnBnClickedBrowseCatalog)
	ON_BN_CLICKED(IDC_BTN_REMOVE_PLUGIN, &CPluginManagerDlg::OnBnClickedRemovePlugin)
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_LIST_PLUGINS, &CPluginManagerDlg::OnLvnItemchangedListPlugins)
END_MESSAGE_MAP()

BOOL CPluginManagerDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	m_listPlugins.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES);
	m_listPlugins.InsertColumn(0, _T("Title"), LVCFMT_LEFT, 170);
	m_listPlugins.InsertColumn(1, _T("Plugin Name"), LVCFMT_LEFT, 170);
	m_listPlugins.InsertColumn(2, _T("OS"), LVCFMT_LEFT, 100);
	m_listPlugins.InsertColumn(3, _T("Source"), LVCFMT_LEFT, 80);

	SetDlgItemText(IDC_STATIC_PLUGINS_DIR, _T("Stored in: ") + PluginStore::GetPluginsRootDir());

	ReloadList();
	return TRUE;
}

void CPluginManagerDlg::ReloadList()
{
	m_plugins = PluginStore::LoadManifest();

	m_suppressCheckNotify = true;
	m_listPlugins.DeleteAllItems();
	for (size_t i = 0; i < m_plugins.size(); ++i)
	{
		const InstalledPlugin& p = m_plugins[i];
		int row = m_listPlugins.InsertItem(static_cast<int>(i), p.title);
		m_listPlugins.SetItemText(row, 1, p.pluginName);
		m_listPlugins.SetItemText(row, 2, p.osTags);
		m_listPlugins.SetItemText(row, 3, p.source);
		m_listPlugins.SetCheck(row, p.enabled ? TRUE : FALSE);
	}
	m_suppressCheckNotify = false;

	UpdateInfoText();
}

void CPluginManagerDlg::UpdateInfoText()
{
	int index = m_listPlugins.GetNextItem(-1, LVNI_SELECTED);
	if (index < 0 || index >= static_cast<int>(m_plugins.size()))
	{
		SetDlgItemText(IDC_STATIC_PLUGIN_INFO, _T(""));
		return;
	}

	const InstalledPlugin& p = m_plugins[index];
	CString hashLine = p.files.empty()
		? CString(_T("(no files)"))
		: (p.files[0].path + _T(": ") + p.files[0].sha256);

	CString text;
	text.Format(_T("%s\r\n\r\nSource: %s\r\n%s\r\nInstalled: %s\r\n\r\n%s"),
		(LPCTSTR)p.description, (LPCTSTR)p.source, (LPCTSTR)p.sourceRef,
		(LPCTSTR)p.installedAt, (LPCTSTR)hashLine);
	SetDlgItemText(IDC_STATIC_PLUGIN_INFO, text);
}

void CPluginManagerDlg::PersistManifest()
{
	CString err;
	if (!PluginStore::SaveManifest(m_plugins, err))
		AfxMessageBox(_T("Failed to save the plugin manifest: ") + err);
}

void CPluginManagerDlg::OnLvnItemchangedListPlugins(NMHDR* pNMHDR, LRESULT* pResult)
{
	*pResult = 0;
	NMLISTVIEW* pNMLV = reinterpret_cast<NMLISTVIEW*>(pNMHDR);
	if (!(pNMLV->uChanged & LVIF_STATE))
		return;

	int index = pNMLV->iItem;

	bool checkChanged = (pNMLV->uOldState & LVIS_STATEIMAGEMASK) != (pNMLV->uNewState & LVIS_STATEIMAGEMASK);
	if (!m_suppressCheckNotify && checkChanged && index >= 0 && index < static_cast<int>(m_plugins.size()))
	{
		bool nowChecked = m_listPlugins.GetCheck(index) != 0;
		InstalledPlugin& p = m_plugins[index];

		if (nowChecked && p.source != _T("local"))
		{
			CString hashLine = p.files.empty() ? CString(_T("(unknown)")) : p.files[0].sha256;
			CString msg;
			msg.Format(_T("This plugin was downloaded from:\r\n%s\r\n\r\n")
				_T("Volatility will import and execute this code with your privileges the next ")
				_T("time you run it. Only enable plugins from sources you trust.\r\n\r\n")
				_T("SHA-256: %s\r\n\r\nEnable this plugin?"),
				(LPCTSTR)p.sourceRef, (LPCTSTR)hashLine);

			if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING) != IDYES)
			{
				m_suppressCheckNotify = true;
				m_listPlugins.SetCheck(index, FALSE);
				m_suppressCheckNotify = false;
				return;
			}
		}

		p.enabled = nowChecked;
		PersistManifest();
	}

	bool justSelected = (pNMLV->uNewState & LVIS_SELECTED) && !(pNMLV->uOldState & LVIS_SELECTED);
	if (justSelected)
		UpdateInfoText();
}

void CPluginManagerDlg::OnBnClickedImportLocal()
{
	CFileDialog dlg(TRUE, _T("py"), NULL, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
		_T("Python Files (*.py)|*.py|All Files (*.*)|*.*||"), this);
	if (dlg.DoModal() != IDOK)
		return;

	CString srcPath = dlg.GetPathName();
	CString fileName = dlg.GetFileName();
	CString baseName = fileName;
	int dot = baseName.ReverseFind(_T('.'));
	if (dot >= 0)
		baseName = baseName.Left(dot);

	CString idPrefix = _T("local-") + baseName;
	idPrefix.MakeLower();
	CString uniqueId = idPrefix;
	int suffix = 2;
	while (std::any_of(m_plugins.begin(), m_plugins.end(),
		[&](const InstalledPlugin& p) { return p.id == uniqueId; }))
	{
		uniqueId.Format(_T("%s-%d"), (LPCTSTR)idPrefix, suffix++);
	}

	CFile srcFile;
	CFileException fe;
	if (!srcFile.Open(srcPath, CFile::modeRead | CFile::typeBinary, &fe))
	{
		AfxMessageBox(_T("Could not open the selected file."));
		return;
	}
	ULONGLONG len64 = srcFile.GetLength();
	std::vector<BYTE> data(static_cast<size_t>(len64));
	if (len64 > 0)
		srcFile.Read(data.data(), static_cast<UINT>(len64));
	srcFile.Close();

	CString destFolder = PluginStore::GetPluginFolder(uniqueId);
	PluginStore::EnsureDirectoryExists(destFolder);
	CString destPath = destFolder + _T("\\") + fileName;

	try
	{
		CFile destFile(destPath, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary);
		if (!data.empty())
			destFile.Write(data.data(), static_cast<UINT>(data.size()));
		destFile.Close();
	}
	catch (CFileException* e)
	{
		e->Delete();
		AfxMessageBox(_T("Could not copy the plugin file into the plugin store."));
		return;
	}

	InstalledPlugin p;
	p.id = uniqueId;
	p.title = baseName;
	p.pluginName = GuessPluginName(baseName);
	p.description = _T("Imported from a local file.");
	p.source = _T("local");
	p.sourceRef = srcPath;
	p.installedAt = PluginStore::CurrentIsoTimestamp();
	p.enabled = false;

	PluginFile f;
	f.path = fileName;
	f.sha256 = PluginStore::Sha256Hex(data);
	f.size = static_cast<long long>(data.size());
	p.files.push_back(f);

	m_plugins.push_back(p);
	PersistManifest();
	ReloadList();

	CString msg;
	msg.Format(_T("Imported as plugin name \"%s\".\r\n\r\n")
		_T("Volatility 3 plugin names are usually the file's module name plus its class name ")
		_T("(e.g. dumpcerts.py -> dumpcerts.Dumpcerts); Vol3tron guessed that pattern here. ")
		_T("If Volatility reports it can't find this plugin, edit \"plugin_name\" for this entry ")
		_T("in the manifest at:\r\n%s"),
		(LPCTSTR)p.pluginName, (LPCTSTR)PluginStore::GetManifestPath());
	AfxMessageBox(msg, MB_ICONINFORMATION);
}

void CPluginManagerDlg::OnBnClickedBrowseCatalog()
{
	CPluginCatalogDlg dlg(this);
	dlg.m_catalogUrl = m_pluginCatalogUrl;
	dlg.DoModal();
	ReloadList();
}

void CPluginManagerDlg::OnBnClickedRemovePlugin()
{
	int index = m_listPlugins.GetNextItem(-1, LVNI_SELECTED);
	if (index < 0 || index >= static_cast<int>(m_plugins.size()))
	{
		AfxMessageBox(_T("Select a plugin to remove first."));
		return;
	}

	const InstalledPlugin& p = m_plugins[index];
	CString msg;
	msg.Format(_T("Remove \"%s\" and delete its files? This can't be undone."), (LPCTSTR)p.title);
	if (AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	CString folder = PluginStore::GetPluginFolder(p.id);

	// SHFILEOPSTRUCT::pFrom needs a buffer holding a list of paths, each
	// null-terminated, with one MORE null terminating the whole list.
	// CString's own implicit terminator only ever accounts for the first
	// one - appending an embedded '\0' as "content" doesn't reliably leave a
	// second real null right after it (whatever happens to follow in the
	// buffer is uninitialized), so build the buffer explicitly instead.
	std::vector<TCHAR> buf(static_cast<size_t>(folder.GetLength()) + 2, _T('\0'));
	memcpy(buf.data(), (LPCTSTR)folder, static_cast<size_t>(folder.GetLength()) * sizeof(TCHAR));

	SHFILEOPSTRUCT op = {};
	op.wFunc = FO_DELETE;
	op.pFrom = buf.data();
	op.fFlags = FOF_NO_UI | FOF_NOCONFIRMATION;
	SHFileOperation(&op);

	m_plugins.erase(m_plugins.begin() + index);
	PersistManifest();
	ReloadList();
}
