#pragma once

#include "SettingsDlg.h"
#include "CsvUtil.h"
#include "PluginCatalog.h"
#include "ProcessRunner.h"
#include "HttpDownloader.h"
#include "BannerCtrl.h"
#include "PlaceholderEditCtrl.h"
#include "ResultCache.h"
#include <vector>
#include <memory>

class CVol3tronDlg : public CDialogEx
{
public:
	explicit CVol3tronDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_VOL3TRON_DIALOG };
#endif

	// Called by CResultListCtrl's "Dump Process" context menu item (any
	// results row with a PID column can trigger this, regardless of which
	// plugin produced it). Prompts for an output folder, then runs
	// windows.pslist.PsList --pid <pid> --dump exactly like a normal Run,
	// landing in its own new tab.
	void RunPidDump(int pid);

	// Exposed so CBatchRunDlg (Run > Run All Plugins & Zip...) can build the
	// exact same command line a normal Run would - same settings, same
	// enabled third-party plugin dirs, same symbol path - rather than
	// duplicating that logic.
	CString BuildCommandLine(int runId, const CString& plugin, const CString& extraArgs,
		const CString& dumpDirOverride = CString()) const;
	CString GetImagePath() const { return m_imagePath; }
	bool IsCacheEnabled() const { return m_appSettings.cacheResultsEnabled; }

protected:
	HICON m_hIcon;

	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual void OnCancel();

	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	afx_msg void OnDestroy();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnTimer(UINT_PTR nIDEvent);

	afx_msg void OnBnClickedBtnBrowse();
	afx_msg void OnBnClickedBtnRun();
	afx_msg void OnBnClickedBtnCancel();
	afx_msg void OnBnClickedBtnSettings();
	afx_msg void OnBnClickedBtnClosetab();
	afx_msg void OnEnChangeEditFilter();
	afx_msg void OnCbnSelchangeComboPlatform();

	afx_msg void OnTcnSelchangeTabResults(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnNMRclickTabResults(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct);
	afx_msg void OnNMDblclkListHistory(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnLvnColumnclickAnyList(UINT id, NMHDR* pNMHDR, LRESULT* pResult);

	afx_msg void OnFileOpenimage();
	afx_msg void OnFileExportcsv();
	afx_msg void OnFileExporttext();
	afx_msg void OnFileExportpdf();
	afx_msg void OnFileExportjson();
	afx_msg void OnFileExportall();
	afx_msg void OnFileExportallText();
	afx_msg void OnFileExportallPdf();
	afx_msg void OnFileExportallJson();
	afx_msg void OnRunRunplugin();
	afx_msg void OnRunCancel();
	afx_msg void OnRunRunallzip();
	afx_msg void OnViewClearhistory();
	afx_msg void OnSettingsOpen();
	afx_msg void OnToolsPlugins();
	afx_msg void OnToolsCheckenv();
	afx_msg void OnAppAbout();
	afx_msg void OnAppExit();
	afx_msg void OnTabClose();
	afx_msg void OnHelpCheckforupdates();
	afx_msg void OnHelpVisitgithub();
	afx_msg void OnToolsClearcache();
	afx_msg void OnRecentImage(UINT id);

	afx_msg LRESULT OnRunComplete(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnDownloadComplete(WPARAM wParam, LPARAM lParam);

	DECLARE_MESSAGE_MAP()

private:
	enum class ExportFormat { Csv, Text, Pdf, Json };

	struct ResultTab
	{
		int runId = 0;
		CString plugin;
		CString imagePath;
		CString extraArgs;
		CString lastFilterText;
		CListCtrl* pList = nullptr;
		std::vector<CString> headers;
		std::vector<CsvUtil::CsvRow> rows; // unfiltered, in current sort order
		int sortColumn = -1;
		bool sortAscending = true;
	};

	CComboBox m_comboPlugin;
	CComboBox m_comboPlatform;
	CTabCtrl m_tabResults;
	CListCtrl m_listHistory;
	CProgressCtrl m_progressRun;
	CProgressCtrl m_progressPlatform;
	CBannerCtrl m_banner;
	CPlaceholderEditCtrl m_editImage;
	CStatic m_welcomePanel;
	CFont m_tabBoldFont;
	CFont m_runButtonBoldFont;

	CString m_imagePath;
	AppSettings m_appSettings;
	int m_nextRunId;
	int m_nextListCtrlId;
	int m_activeRunId;
	int m_contextTabIndex;
	DWORD m_runStartTick;
	CRect m_tabDisplayRect;

	// Layout offsets below the tab control, captured once from the dialog's
	// as-designed .rc positions (see CaptureLayoutMetrics) and reapplied on
	// every resize, so LayoutControls doesn't depend on guessed pixel
	// constants that silently drift out of sync whenever the .rc changes.
	int m_bottomReserve = 0;
	int m_historyLabelX = 0;
	int m_historyLabelOffsetY = 0;
	int m_closeTabOffsetY = 0;
	int m_historyListOffsetY = 0;
	int m_historyListHeight = 0;
	int m_statusOffsetY = 0;
	int m_statusHeight = 0;
	int m_progressBarWidth = 0;
	int m_statusProgressGap = 0;

	// Same idea, for the top row: every right-anchored control (Browse,
	// Settings, the tab control, Close Tab, the history list, the status
	// bar) shares one designed right margin, and each horizontally-chained
	// control pair (image edit -> Browse, Settings -> Cancel -> Run ->
	// Extra Args) has its own designed gap.
	int m_rightMargin = 0;
	int m_imageEditGap = 0;
	int m_settingsCancelGap = 0;
	int m_cancelRunGap = 0;
	int m_runArgsEditGap = 0;

	// Info about the run currently in flight, so OnRunComplete knows what it was for.
	CString m_pendingImagePath;
	CString m_pendingPlugin;
	CString m_pendingArgs;

	// Environment checks (Python / Volatility 3 presence) run through the
	// same async CProcessRunner as real plugin runs, distinguished by these
	// reserved negative run ids so OnRunComplete can route them separately
	// from a normal plugin result.
	bool m_pythonFound = false;
	bool m_envCheckSilent = true;

	// Idle tips: a rotating one-liner scrolled marquee-style through the
	// status label whenever nothing more important has been shown there for
	// a while (see SetStatusText/OnTimer) - fills the same "dead" moment the
	// welcome panel addresses for the results area, just for the status bar.
	DWORD m_lastStatusChangeTick = 0;
	bool m_showingIdleTip = false;
	int m_lastTipIndex = -1;
	CString m_currentTip;
	int m_tipScrollOffset = 0;
	void PickNextIdleTip();
	void AdvanceIdleTip();

	std::vector<std::unique_ptr<ResultTab>> m_tabs;

	void CaptureLayoutMetrics();
	void LayoutControls();
	void PopulatePluginCombo();
	PluginCatalog::TargetOS GetSelectedPlatform() const;
	void UpdateRunButtonsState(bool running);
	void SetStatusText(const CString& text);
	void UpdateWelcomePanelVisibility();
	void BrowseForImage();
	void MaybePromptAutoAnalyze();

	// Kicks off a quick, silent banners.Banners scan whenever a new image
	// is loaded (Browse or Recent Images), and auto-selects the Platform
	// combo based on what it finds - banners.Banners only positively
	// identifies Linux/Mac (it scans for their kernel version banner
	// strings), so the absence of either is treated as Windows, this tool's
	// most common case, rather than left ambiguous.
	bool m_platformDetectPending = false;
	void StartPlatformDetection();
	void HandlePlatformDetectionResult(const CProcessRunner::Result& result);
	void StartRun(int runId, const CString& plugin, const CString& extraArgs, const CString& cmd);
	ResultTab* CreateResultTab(int runId, const CString& plugin, const CString& imagePath, const CString& extraArgs);
	void SetupColumns(ResultTab* tab);
	ResultTab* GetActiveTab();
	ResultTab* FindTabByRunId(int runId);
	void SelectTab(int index);
	void RefreshActiveTabView();
	void CloseTab(int index);
	void PopulateListFromRows(ResultTab* tab, const CString& filterText);
	void AppendHistoryEntry(int runId, const CString& imagePath, const CString& plugin, const CString& extraArgs, DWORD durationMs, const CString& status);
	void ExportTab(ResultTab* tab, ExportFormat format);
	void ExportAllTabs(ExportFormat format);
	static CString ExportFileFilter(ExportFormat format);
	static CString ExportFileExtension(ExportFormat format);
	void WriteTabularFile(const CString& path, const CString& title,
		const std::vector<CString>& headers, const std::vector<CsvUtil::CsvRow>& rows, ExportFormat format);

	void StartEnvironmentChecks(bool silent);
	void StartVolatilityCheck();
	void StartPipInstallVolatility();
	void HandlePythonCheckResult(const CProcessRunner::Result& result);
	void HandleVolatilityCheckResult(const CProcessRunner::Result& result);
	void HandlePipInstallResult(const CProcessRunner::Result& result);

	// Checks GitHub's "latest release" API for a newer version than this
	// build. Only works once the repo is public (the endpoint 404s for a
	// private one without an auth token this exe can't safely embed) - until
	// then this is a scaffolded no-op that just reports the fetch failure.
	bool m_updateCheckSilent = true;
	void StartUpdateCheck(bool silent);
	void HandleUpdateCheckResult(const CHttpDownloader::Result& result);

	// Recently loaded images, newest first, persisted across sessions
	// (Settings profile) and shown under File > Recent Images so a past
	// image doesn't need to be re-located via Browse.
	std::vector<CString> m_recentImages;
	void LoadRecentImages();
	void SaveRecentImages();
	void AddRecentImage(const CString& path);
	void RebuildRecentImagesMenu();

	// Builds a result tab from CSV text (Volatility's raw "-r csv" stdout,
	// live or cached) using m_pendingPlugin/m_pendingImagePath/m_pendingArgs
	// for the new tab's identity. Returns false if the text had no rows
	// (not even a header), in which case no tab was created.
	bool PopulateResultTabFromCsv(int runId, const CString& csvText);

	bool ConfirmExit();
};
