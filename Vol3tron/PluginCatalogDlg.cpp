#include "pch.h"
#include "Vol3tron.h"
#include "PluginCatalogDlg.h"
#include "PluginStore.h"
#include "JsonUtil.h"

#include <atlconv.h>
#include <memory>

CPluginCatalogDlg::CPluginCatalogDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_PLUGIN_CATALOG_DIALOG, pParent)
{
}

void CPluginCatalogDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST_CATALOG, m_listCatalog);
}

BEGIN_MESSAGE_MAP(CPluginCatalogDlg, CDialogEx)
	ON_BN_CLICKED(IDC_BTN_FETCH_CATALOG, &CPluginCatalogDlg::OnBnClickedFetchCatalog)
	ON_BN_CLICKED(IDC_BTN_INSTALL_SELECTED, &CPluginCatalogDlg::OnBnClickedInstallSelected)
	ON_MESSAGE(CHttpDownloader::WM_DOWNLOAD_COMPLETE, &CPluginCatalogDlg::OnDownloadComplete)
END_MESSAGE_MAP()

BOOL CPluginCatalogDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	m_listCatalog.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
	m_listCatalog.InsertColumn(0, _T("Title"), LVCFMT_LEFT, 150);
	m_listCatalog.InsertColumn(1, _T("Plugin Name"), LVCFMT_LEFT, 150);
	m_listCatalog.InsertColumn(2, _T("OS"), LVCFMT_LEFT, 90);
	m_listCatalog.InsertColumn(3, _T("Author"), LVCFMT_LEFT, 120);
	m_listCatalog.InsertColumn(4, _T("Description"), LVCFMT_LEFT, 280);

	SetDlgItemText(IDC_EDIT_CATALOG_FETCH_URL, m_catalogUrl);

	if (!m_catalogUrl.IsEmpty())
		StartFetchCatalog();
	else
		SetStatus(_T("Enter a catalog URL and click Fetch."));

	return TRUE;
}

void CPluginCatalogDlg::SetStatus(const CString& text)
{
	SetDlgItemText(IDC_STATIC_CATALOG_STATUS, text);
}

void CPluginCatalogDlg::OnBnClickedFetchCatalog()
{
	CString url;
	GetDlgItemText(IDC_EDIT_CATALOG_FETCH_URL, url);
	url.Trim();
	if (url.IsEmpty())
	{
		AfxMessageBox(_T("Enter a catalog URL first."));
		return;
	}
	m_catalogUrl = url;
	StartFetchCatalog();
}

void CPluginCatalogDlg::StartFetchCatalog()
{
	SetStatus(_T("Fetching catalog..."));
	GetDlgItem(IDC_BTN_FETCH_CATALOG)->EnableWindow(FALSE);
	CHttpDownloader::DownloadAsync(this, 1, m_catalogUrl);
}

void CPluginCatalogDlg::PopulateList()
{
	m_listCatalog.DeleteAllItems();
	for (size_t i = 0; i < m_catalogPlugins.size(); ++i)
	{
		const CatalogPlugin& p = m_catalogPlugins[i];
		int row = m_listCatalog.InsertItem(static_cast<int>(i), p.title);
		m_listCatalog.SetItemText(row, 1, p.pluginName);
		m_listCatalog.SetItemText(row, 2, p.osTags);
		m_listCatalog.SetItemText(row, 3, p.author);
		m_listCatalog.SetItemText(row, 4, p.description);
	}
}

bool CPluginCatalogDlg::ParseCatalog(const CString& json, CString& errorMsg)
{
	Json::Value root;
	if (!Json::Parse(json, root, errorMsg))
		return false;

	m_catalogPlugins.clear();
	const Json::Value& plugins = root.Get(_T("plugins"));
	for (size_t i = 0; i < plugins.Size(); ++i)
	{
		const Json::Value& pv = plugins.At(i);
		CatalogPlugin cp;
		cp.id = pv.Get(_T("id")).AsString();
		cp.pluginName = pv.Get(_T("plugin_name")).AsString();
		cp.title = pv.Get(_T("title")).AsString();
		cp.description = pv.Get(_T("description")).AsString();
		cp.author = pv.Get(_T("author")).AsString();
		cp.sourceRepo = pv.Get(_T("source_repo")).AsString();
		cp.homepage = pv.Get(_T("homepage")).AsString();

		const Json::Value& osArr = pv.Get(_T("os"));
		CString osTags;
		for (size_t j = 0; j < osArr.Size(); ++j)
		{
			if (!osTags.IsEmpty())
				osTags += _T(",");
			osTags += osArr.At(j).AsString();
		}
		cp.osTags = osTags;

		const Json::Value& filesArr = pv.Get(_T("files"));
		for (size_t j = 0; j < filesArr.Size(); ++j)
		{
			const Json::Value& fv = filesArr.At(j);
			CatalogPluginFile f;
			f.path = fv.Get(_T("path")).AsString();
			f.url = fv.Get(_T("url")).AsString();
			f.sha256 = fv.Get(_T("sha256")).AsString();
			f.size = static_cast<long long>(fv.Get(_T("size")).AsNumber());
			cp.files.push_back(f);
		}

		if (!cp.id.IsEmpty() && !cp.files.empty())
			m_catalogPlugins.push_back(cp);
	}
	return true;
}

LRESULT CPluginCatalogDlg::OnDownloadComplete(WPARAM wParam, LPARAM lParam)
{
	std::unique_ptr<CHttpDownloader::Result> result(reinterpret_cast<CHttpDownloader::Result*>(lParam));
	int requestId = static_cast<int>(wParam);

	if (requestId == 1)
		OnCatalogFetched(*result);
	else if (requestId == 2)
		OnInstallFileDownloaded(*result);

	return 0;
}

void CPluginCatalogDlg::OnCatalogFetched(const CHttpDownloader::Result& result)
{
	GetDlgItem(IDC_BTN_FETCH_CATALOG)->EnableWindow(TRUE);

	if (!result.success)
	{
		CString cached;
		CString cachedErr;
		if (PluginStore::LoadCatalogCache(cached) && ParseCatalog(cached, cachedErr))
		{
			PopulateList();
			CString msg;
			msg.Format(_T("Couldn't reach the network (%s). Showing the last cached catalog (%d plugin(s))."),
				(LPCTSTR)(result.errorMessage.IsEmpty() ? CString(_T("unknown error")) : result.errorMessage),
				static_cast<int>(m_catalogPlugins.size()));
			SetStatus(msg);
			return;
		}

		SetStatus(_T("Failed to fetch catalog: ") +
			(result.errorMessage.IsEmpty() ? CString(_T("unknown error")) : result.errorMessage));
		return;
	}

	CStringA utf8(reinterpret_cast<const char*>(result.data.empty() ? (const BYTE*)"" : result.data.data()),
		static_cast<int>(result.data.size()));
	CString text(CA2T(utf8, CP_UTF8));

	CString err;
	if (!ParseCatalog(text, err))
	{
		SetStatus(_T("Catalog fetch OK but failed to parse: ") + err);
		return;
	}

	CString cacheErr;
	PluginStore::SaveCatalogCache(text, cacheErr);

	PopulateList();
	CString msg;
	msg.Format(_T("Loaded %d plugin(s) from the catalog."), static_cast<int>(m_catalogPlugins.size()));
	SetStatus(msg);
}

void CPluginCatalogDlg::OnBnClickedInstallSelected()
{
	int index = m_listCatalog.GetNextItem(-1, LVNI_SELECTED);
	if (index < 0 || index >= static_cast<int>(m_catalogPlugins.size()))
	{
		AfxMessageBox(_T("Select a plugin to install first."));
		return;
	}
	if (m_installPluginIndex >= 0)
	{
		AfxMessageBox(_T("A download is already in progress."));
		return;
	}

	m_installPluginIndex = index;
	m_installFileIndex = 0;
	m_installFileData.clear();
	GetDlgItem(IDC_BTN_INSTALL_SELECTED)->EnableWindow(FALSE);
	DownloadNextInstallFile();
}

void CPluginCatalogDlg::DownloadNextInstallFile()
{
	const CatalogPlugin& p = m_catalogPlugins[m_installPluginIndex];
	if (m_installFileIndex >= static_cast<int>(p.files.size()))
	{
		FinishInstall();
		return;
	}

	SetStatus(_T("Downloading ") + p.files[m_installFileIndex].path + _T("..."));
	CHttpDownloader::DownloadAsync(this, 2, p.files[m_installFileIndex].url);
}

void CPluginCatalogDlg::OnInstallFileDownloaded(const CHttpDownloader::Result& result)
{
	const CatalogPlugin& cp = m_catalogPlugins[m_installPluginIndex];
	const CatalogPluginFile& expected = cp.files[m_installFileIndex];

	if (!result.success)
	{
		AfxMessageBox(_T("Download failed: ") + result.errorMessage);
		SetStatus(_T("Install cancelled."));
		AbortInstall();
		return;
	}

	CString actualHash = PluginStore::Sha256Hex(result.data);
	if (!expected.sha256.IsEmpty() && actualHash.CompareNoCase(expected.sha256) != 0)
	{
		CString msg;
		msg.Format(_T("The downloaded file does not match the catalog's recorded hash - the ")
			_T("source may have changed since this catalog was built.\r\n\r\nExpected: %s\r\nGot: %s")
			_T("\r\n\r\nInstall anyway?"), (LPCTSTR)expected.sha256, (LPCTSTR)actualHash);
		if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING) != IDYES)
		{
			SetStatus(_T("Install cancelled."));
			AbortInstall();
			return;
		}
	}

	m_installFileData.push_back(result.data);
	++m_installFileIndex;
	DownloadNextInstallFile();
}

void CPluginCatalogDlg::FinishInstall()
{
	const CatalogPlugin& cp = m_catalogPlugins[m_installPluginIndex];

	CString folder = PluginStore::GetPluginFolder(cp.id);
	PluginStore::EnsureDirectoryExists(folder);

	InstalledPlugin ip;
	ip.id = cp.id;
	ip.title = cp.title;
	ip.pluginName = cp.pluginName;
	ip.description = cp.description;
	ip.osTags = cp.osTags;
	ip.source = _T("catalog");
	ip.sourceRef = cp.sourceRepo;
	ip.installedAt = PluginStore::CurrentIsoTimestamp();
	ip.enabled = false;

	bool writeFailed = false;
	for (size_t i = 0; i < cp.files.size(); ++i)
	{
		CString destPath = folder + _T("\\") + cp.files[i].path;
		int slash = destPath.ReverseFind(_T('\\'));
		if (slash > 0)
			PluginStore::EnsureDirectoryExists(destPath.Left(slash));

		try
		{
			CFile f(destPath, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary);
			if (!m_installFileData[i].empty())
				f.Write(m_installFileData[i].data(), static_cast<UINT>(m_installFileData[i].size()));
			f.Close();
		}
		catch (CFileException* e)
		{
			e->Delete();
			writeFailed = true;
			break;
		}

		PluginFile pf;
		pf.path = cp.files[i].path;
		pf.sha256 = PluginStore::Sha256Hex(m_installFileData[i]);
		pf.size = static_cast<long long>(m_installFileData[i].size());
		ip.files.push_back(pf);
	}

	if (writeFailed)
	{
		AfxMessageBox(_T("Failed to write the plugin's files to disk."));
		AbortInstall();
		return;
	}

	std::vector<InstalledPlugin> manifest = PluginStore::LoadManifest();
	bool replaced = false;
	for (auto& existing : manifest)
	{
		if (existing.id == ip.id)
		{
			existing = ip;
			replaced = true;
			break;
		}
	}
	if (!replaced)
		manifest.push_back(ip);

	CString err;
	PluginStore::SaveManifest(manifest, err);

	SetStatus(_T("Installed \"") + cp.title + _T("\" (disabled by default - enable it from the Plugin Manager list)."));
	AbortInstall();
}

void CPluginCatalogDlg::AbortInstall()
{
	m_installPluginIndex = -1;
	m_installFileIndex = 0;
	m_installFileData.clear();
	GetDlgItem(IDC_BTN_INSTALL_SELECTED)->EnableWindow(TRUE);
}
