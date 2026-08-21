#pragma once

// Persisted configuration for how to invoke Volatility 3.
struct AppSettings
{
	bool useVolExecutable = true;      // true: run volExePath directly ("vol.exe ...")
	CString volExePath = _T("vol.exe"); // used when useVolExecutable is true

	CString scriptPythonPath = _T("python.exe"); // used when useVolExecutable is false
	CString volScriptPath;             // path to vol.py, used when useVolExecutable is false

	CString symbolPath;                // optional, passed as -s
	CString extraGlobalArgs;           // inserted before the plugin name on every run

	// Root directory for plugins that dump files (dumpfiles, procdump,
	// moddump, ...); each run gets its own timestamped subfolder under this,
	// passed as -o, so dumped files don't land in Vol3tron's working
	// directory or collide between runs.
	CString dumpOutputDir;

	CString pluginCatalogUrl;          // default URL for Tools > Manage Plugins > Browse Catalog

	// Whether loading an image prompts to immediately run a quick sanity-check
	// plugin (windows.info.Info) against it.
	bool autoAnalyzePrompt = true;

	// Whether to silently check GitHub for a newer release on startup.
	bool checkForUpdatesOnStartup = true;

	// Whether a successful run's raw CSV output gets cached to disk (keyed
	// by image + plugin + extra args) and served back instead of re-running
	// Volatility for an identical request against the same image.
	bool cacheResultsEnabled = true;

	// Whether loading an image kicks off a quick, silent banners.Banners
	// scan to auto-select the Platform combo (Windows/Linux/macOS).
	bool autoDetectPlatform = true;

	void Load();
	void Save() const;
};

class CSettingsDlg : public CDialogEx
{
public:
	explicit CSettingsDlg(CWnd* pParent = nullptr);

	AppSettings m_settings;

#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_SETTINGS_DIALOG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	afx_msg void OnBnClickedBrowseVolexe();
	afx_msg void OnBnClickedBrowseScriptPython();
	afx_msg void OnBnClickedBrowseVolscript();
	afx_msg void OnBnClickedBrowseSymbolpath();
	afx_msg void OnBnClickedBrowseDumpdir();

	DECLARE_MESSAGE_MAP()

	CString m_volExePath;
	CString m_scriptPythonPath;
	CString m_volScriptPath;
	CString m_symbolPath;
	CString m_dumpOutputDir;
	CString m_extraGlobalArgs;
	CString m_pluginCatalogUrl;
	BOOL m_autoAnalyzePrompt;
	BOOL m_checkForUpdates;
	BOOL m_cacheResultsEnabled;
	BOOL m_autoDetectPlatform;
	int m_invocationMode; // 0 = vol executable, 1 = python.exe + vol.py
};
