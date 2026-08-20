#pragma once

#include "PluginStore.h"
#include <vector>

// Lists locally-installed third-party plugins (imported or previously
// downloaded from a catalog), with a checkbox to enable/disable each one,
// import-from-file, remove, and a button to open the catalog browser.
class CPluginManagerDlg : public CDialogEx
{
public:
	explicit CPluginManagerDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_PLUGIN_MANAGER_DIALOG };
#endif

	// Set by the caller before DoModal(); used to seed the catalog browser.
	CString m_pluginCatalogUrl;

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();

	afx_msg void OnBnClickedImportLocal();
	afx_msg void OnBnClickedBrowseCatalog();
	afx_msg void OnBnClickedRemovePlugin();
	afx_msg void OnLvnItemchangedListPlugins(NMHDR* pNMHDR, LRESULT* pResult);

	DECLARE_MESSAGE_MAP()

private:
	CListCtrl m_listPlugins;
	std::vector<InstalledPlugin> m_plugins;
	bool m_suppressCheckNotify = false;

	void ReloadList();
	void UpdateInfoText();
	void PersistManifest();
};
