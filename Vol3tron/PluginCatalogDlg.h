#pragma once

#include "HttpDownloader.h"
#include <vector>

struct CatalogPluginFile
{
	CString path;
	CString url;
	CString sha256;
	long long size = 0;
};

struct CatalogPlugin
{
	CString id;
	CString pluginName;
	CString title;
	CString description;
	CString osTags; // comma-joined
	CString author;
	CString sourceRepo;
	CString homepage;
	std::vector<CatalogPluginFile> files;
};

// Fetches a plugin catalog (JSON) from a user-supplied URL and lets the user
// install one of its entries into Vol3tron's local plugin store. Every
// installed plugin lands disabled; enabling it happens back in the Plugin
// Manager list, with its own trust warning.
class CPluginCatalogDlg : public CDialogEx
{
public:
	explicit CPluginCatalogDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_PLUGIN_CATALOG_DIALOG };
#endif

	CString m_catalogUrl;

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();

	afx_msg void OnBnClickedFetchCatalog();
	afx_msg void OnBnClickedInstallSelected();
	afx_msg LRESULT OnDownloadComplete(WPARAM wParam, LPARAM lParam);

	DECLARE_MESSAGE_MAP()

private:
	CListCtrl m_listCatalog;
	std::vector<CatalogPlugin> m_catalogPlugins;

	int m_installPluginIndex = -1;
	int m_installFileIndex = 0;
	std::vector<std::vector<BYTE>> m_installFileData;

	void SetStatus(const CString& text);
	void StartFetchCatalog();
	void PopulateList();
	bool ParseCatalog(const CString& json, CString& errorMsg);

	void OnCatalogFetched(const CHttpDownloader::Result& result);
	void DownloadNextInstallFile();
	void OnInstallFileDownloaded(const CHttpDownloader::Result& result);
	void FinishInstall();
	void AbortInstall();
};
