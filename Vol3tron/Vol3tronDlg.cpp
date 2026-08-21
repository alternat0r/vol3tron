#include "pch.h"
#include <atlconv.h>
#include <algorithm>
#include <cstdlib>
#include <shellapi.h>
#include <uxtheme.h>
#include "Vol3tron.h"
#include "Vol3tronDlg.h"
#include "ProcessRunner.h"
#include "PluginCatalog.h"
#include "PluginManagerDlg.h"
#include "PluginStore.h"
#include "PdfUtil.h"
#include "ResultListCtrl.h"
#include "Version.h"
#include "SystemInfoUtil.h"
#include "LogoCtrl.h"
#include "HttpDownloader.h"
#include "JsonUtil.h"
#include "ResultCache.h"
#include "BatchRunDlg.h"
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uxtheme.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
	// Reserved run ids for environment checks, distinguishing them from
	// real plugin runs (which always use positive, incrementing ids) in
	// OnRunComplete.
	const int kPythonCheckRunId = -1;
	const int kVolatilityCheckRunId = -2;
	const int kPipInstallRunId = -3;
	const int kPlatformDetectRunId = -4;

	// GitHub's unauthenticated "latest release" API - works today only for a
	// public repo (this one is currently private, so every check will just
	// fail with an HTTP error until that changes; see StartUpdateCheck).
	const int kUpdateCheckRequestId = 1;
	const TCHAR* const kUpdateCheckApiUrl = _T("https://api.github.com/repos/alternat0r/vol3tron/releases/latest");

	CString StripLeadingV(const CString& s)
	{
		return (!s.IsEmpty() && (s[0] == _T('v') || s[0] == _T('V'))) ? s.Mid(1) : s;
	}

	std::vector<int> ParseVersionParts(const CString& s)
	{
		std::vector<int> parts;
		int start = 0;
		while (start <= s.GetLength())
		{
			int dot = s.Find(_T('.'), start);
			CString token = (dot < 0) ? s.Mid(start) : s.Mid(start, dot - start);
			parts.push_back(_ttoi(token));
			if (dot < 0)
				break;
			start = dot + 1;
		}
		return parts;
	}

	// True if remoteTag (a GitHub release tag, e.g. "v1.2.0" or "1.2.0") is a
	// strictly newer version than localVersion (VER_FILEVERSION_STR, "X.Y.Z").
	bool IsNewerVersion(const CString& remoteTag, const CString& localVersion)
	{
		std::vector<int> remote = ParseVersionParts(StripLeadingV(remoteTag));
		std::vector<int> local = ParseVersionParts(StripLeadingV(localVersion));
		size_t count = (std::max)(remote.size(), local.size());
		for (size_t i = 0; i < count; ++i)
		{
			int r = i < remote.size() ? remote[i] : 0;
			int l = i < local.size() ? local[i] : 0;
			if (r != l)
				return r > l;
		}
		return false;
	}

	// How long the status label leaves a real message alone before idle tips
	// start cycling through it, and how fast the marquee scrolls once it does.
	const DWORD kIdleTipDelayMs = 8000;
	const DWORD kIdleTipTickMs = 200;
	const UINT_PTR kIdleTipTimerId = 1;

	const TCHAR* const kIdleTips[] = {
		_T("Tip: Right-click any result row to copy it, or (for a PID column) dump that process's memory."),
		_T("Tip: Ctrl+C copies the selected result row to the clipboard, tab-separated."),
		_T("Tip: The Filter box live-searches across every column in the current tab."),
		_T("Tip: Double-click a History entry to jump back to that run's tab, if it's still open."),
		_T("Tip: Extra args are passed through as typed - quote values with spaces, e.g. --pid \"1234\"."),
		_T("Tip: File > Export Current/All Tabs writes to CSV, plain text, or PDF."),
		_T("Tip: Tools > Manage Plugins lets you import a local .py plugin or browse a catalog."),
		_T("Tip: You can drag this window from anywhere on the banner, not just the title bar."),
		_T("Tip: Alt+ a letter jumps straight to that field or button - underlines show which one."),
		_T("Tip: Loading an image can auto-run windows.info.Info as a sanity check - toggle in Settings."),
	};
}

namespace
{
	CString GetFileNameOnly(const CString& path)
	{
		int pos = path.ReverseFind(_T('\\'));
		if (pos < 0)
			pos = path.ReverseFind(_T('/'));
		return (pos >= 0) ? path.Mid(pos + 1) : path;
	}

	// A plain (non-template) helper avoids the ambiguous overload resolution
	// std::max<T> runs into here, since CRect members are LONG rather than int.
	int AtLeast(int minVal, int val)
	{
		return val < minVal ? minVal : val;
	}

	bool TryParseNumber(const CString& s, double& out)
	{
		CString t = s;
		t.Trim();
		if (t.IsEmpty())
			return false;

		LPCTSTR start = t;
		TCHAR* end = nullptr;
		double v = _tcstod(start, &end);
		if (end == start)
			return false;
		while (*end == _T(' '))
			++end;
		if (*end != 0)
			return false;

		out = v;
		return true;
	}

	// Writes text to path as UTF-8 with a BOM. CFile::Open throws a
	// CFileException on failure when no CFileException* output parameter is
	// supplied, so no separate failure check is needed here.
	void WriteUtf8TextFile(const CString& path, const CString& text)
	{
		CFile file(path, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary);

		static const BYTE bom[3] = { 0xEF, 0xBB, 0xBF };
		file.Write(bom, 3);

		CStringA utf8(CT2A(text, CP_UTF8));
		file.Write((LPCSTR)utf8, utf8.GetLength());
		file.Close();
	}

	void WriteCsvToFile(const CString& path, const std::vector<CString>& headers,
		const std::vector<CsvUtil::CsvRow>& rows)
	{
		WriteUtf8TextFile(path, CsvUtil::WriteDocument(headers, rows));
	}

	void WriteTextToFile(const CString& path, const CString& title,
		const std::vector<CString>& headers, const std::vector<CsvUtil::CsvRow>& rows)
	{
		std::vector<int> widths = CsvUtil::ComputeDisplayWidths(headers, rows);

		CString out = title + _T("\r\n\r\n");
		out += CsvUtil::FormatPlainRow(headers, widths) + _T("\r\n");

		CsvUtil::CsvRow dashes;
		for (int w : widths)
			dashes.push_back(CString(_T('-'), w));
		out += CsvUtil::FormatPlainRow(dashes, widths) + _T("\r\n");

		for (const auto& row : rows)
			out += CsvUtil::FormatPlainRow(row, widths) + _T("\r\n");

		WriteUtf8TextFile(path, out);
	}

	// Every value comes out as a JSON string - Volatility's own "-r csv"
	// render already flattened everything to text by the time it reaches
	// Vol3tron (see CsvUtil::CsvRow), so there's no original numeric/bool
	// type left to recover here; a consumer that wants numbers can parse
	// them back out of these strings itself.
	void WriteJsonToFile(const CString& path, const CString& title,
		const std::vector<CString>& headers, const std::vector<CsvUtil::CsvRow>& rows)
	{
		Json::Value root = Json::Value::MakeObject();
		root.Set(_T("plugin"), Json::Value::MakeString(title));

		Json::Value jsonRows = Json::Value::MakeArray();
		for (const auto& row : rows)
		{
			Json::Value obj = Json::Value::MakeObject();
			for (size_t i = 0; i < headers.size(); ++i)
				obj.Set(headers[i], Json::Value::MakeString(i < row.size() ? row[i] : CString()));
			jsonRows.Append(obj);
		}
		root.Set(_T("rows"), jsonRows);

		WriteUtf8TextFile(path, Json::Stringify(root));
	}
}

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg() : CDialogEx(IDD_ABOUTBOX) {}
	enum { IDD = IDD_ABOUTBOX };

protected:
	virtual void DoDataExchange(CDataExchange* pDX) override
	{
		CDialogEx::DoDataExchange(pDX);
		DDX_Control(pDX, IDC_STATIC_LOGO, m_logo);
	}

	virtual BOOL OnInitDialog() override
	{
		CDialogEx::OnInitDialog();

		SetDlgItemText(IDC_STATIC_ABOUT_VERSION,
			_T("Version ") _T(VER_FILEVERSION_STR));

		// A plain, same-size-as-everything-else title reads as an
		// afterthought - bump it up and bold it so it actually looks like a
		// heading, the way a real "about" box's product name usually does.
		{
			LOGFONT lf = {};
			GetFont()->GetLogFont(&lf);
			lf.lfHeight = (LONG)(lf.lfHeight * 1.6);
			lf.lfWeight = FW_BOLD;
			m_titleFont.CreateFontIndirect(&lf);
			GetDlgItem(IDC_STATIC_ABOUT_TITLE)->SetFont(&m_titleFont);
		}

		// The dialog template only reserves rough placeholder space for the
		// logo; CLogoCtrl::PreSubclassWindow (already run by now, via the
		// DDX_Control binding CDialogEx::OnInitDialog just did above) pins it
		// to the bitmap's real pixel size instead, which rarely matches that
		// guess. Rather than hand-tune DLU offsets to approximate it, measure
		// the real geometry once here and stack everything below it exactly -
		// the same approach the main dialog's LayoutControls uses.
		CRect client;
		GetClientRect(&client);

		CRect logoRc;
		m_logo.GetWindowRect(&logoRc);
		ScreenToClient(&logoRc);
		m_logo.SetWindowPos(NULL, (client.Width() - logoRc.Width()) / 2, logoRc.top, 0, 0,
			SWP_NOSIZE | SWP_NOZORDER);

		const int kGap = 10;
		int y = logoRc.top + logoRc.Height() + kGap;

		struct { UINT id; int extraGapBefore; } rows[] = {
			{ IDC_STATIC_ABOUT_TITLE, 0 },
			{ IDC_STATIC_ABOUT_VERSION, 2 },
			{ IDC_STATIC_ABOUT_DESC, 8 },
			{ IDC_STATIC_ABOUT_DISCLAIMER, 4 },
			{ IDC_STATIC_ABOUT_SEP, 10 },
		};
		for (const auto& row : rows)
		{
			y += row.extraGapBefore;
			CWnd* pWnd = GetDlgItem(row.id);
			CRect rc;
			pWnd->GetWindowRect(&rc);
			ScreenToClient(&rc);
			pWnd->SetWindowPos(NULL, rc.left, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
			y += rc.Height();
		}
		y += kGap;

		CWnd* pOk = GetDlgItem(IDOK);
		CRect okRc;
		pOk->GetWindowRect(&okRc);
		ScreenToClient(&okRc);
		pOk->SetWindowPos(NULL, (client.Width() - okRc.Width()) / 2, y, 0, 0,
			SWP_NOSIZE | SWP_NOZORDER);
		y += okRc.Height() + 7;

		CRect windowRc;
		GetWindowRect(&windowRc);
		int chrome = windowRc.Height() - client.Height();
		SetWindowPos(NULL, 0, 0, windowRc.Width(), y + chrome, SWP_NOMOVE | SWP_NOZORDER);
		CenterWindow();

		return TRUE;
	}

	CLogoCtrl m_logo;
	CFont m_titleFont;
};

CVol3tronDlg::CVol3tronDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_VOL3TRON_DIALOG, pParent)
	, m_hIcon(NULL)
	, m_nextRunId(1)
	, m_nextListCtrlId(2000)
	, m_activeRunId(0)
	, m_contextTabIndex(-1)
	, m_runStartTick(0)
{
}

void CVol3tronDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_COMBO_PLUGIN, m_comboPlugin);
	DDX_Control(pDX, IDC_COMBO_PLATFORM, m_comboPlatform);
	DDX_Control(pDX, IDC_TAB_RESULTS, m_tabResults);
	DDX_Control(pDX, IDC_LIST_HISTORY, m_listHistory);
	DDX_Control(pDX, IDC_PROGRESS_RUN, m_progressRun);
	DDX_Control(pDX, IDC_PROGRESS_PLATFORM, m_progressPlatform);
	DDX_Control(pDX, IDC_STATIC_BANNER, m_banner);
	DDX_Control(pDX, IDC_EDIT_IMAGE, m_editImage);
}

BEGIN_MESSAGE_MAP(CVol3tronDlg, CDialogEx)
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_WM_DESTROY()
	ON_WM_SIZE()
	ON_WM_GETMINMAXINFO()
	ON_WM_LBUTTONDOWN()
	ON_WM_TIMER()
	ON_BN_CLICKED(IDC_BTN_BROWSE, &CVol3tronDlg::OnBnClickedBtnBrowse)
	ON_BN_CLICKED(IDC_BTN_RUN, &CVol3tronDlg::OnBnClickedBtnRun)
	ON_BN_CLICKED(IDC_BTN_CANCEL, &CVol3tronDlg::OnBnClickedBtnCancel)
	ON_BN_CLICKED(IDC_BTN_SETTINGS, &CVol3tronDlg::OnBnClickedBtnSettings)
	ON_BN_CLICKED(IDC_BTN_CLOSETAB, &CVol3tronDlg::OnBnClickedBtnClosetab)
	ON_EN_CHANGE(IDC_EDIT_FILTER, &CVol3tronDlg::OnEnChangeEditFilter)
	ON_CBN_SELCHANGE(IDC_COMBO_PLATFORM, &CVol3tronDlg::OnCbnSelchangeComboPlatform)
	ON_NOTIFY(TCN_SELCHANGE, IDC_TAB_RESULTS, &CVol3tronDlg::OnTcnSelchangeTabResults)
	ON_NOTIFY(NM_RCLICK, IDC_TAB_RESULTS, &CVol3tronDlg::OnNMRclickTabResults)
	ON_WM_DRAWITEM()
	ON_NOTIFY(NM_DBLCLK, IDC_LIST_HISTORY, &CVol3tronDlg::OnNMDblclkListHistory)
	ON_NOTIFY_RANGE(LVN_COLUMNCLICK, 2000, 9000, &CVol3tronDlg::OnLvnColumnclickAnyList)
	ON_COMMAND(ID_FILE_OPENIMAGE, &CVol3tronDlg::OnFileOpenimage)
	ON_COMMAND(ID_FILE_EXPORTCSV, &CVol3tronDlg::OnFileExportcsv)
	ON_COMMAND(ID_FILE_EXPORTTEXT, &CVol3tronDlg::OnFileExporttext)
	ON_COMMAND(ID_FILE_EXPORTPDF, &CVol3tronDlg::OnFileExportpdf)
	ON_COMMAND(ID_FILE_EXPORTJSON, &CVol3tronDlg::OnFileExportjson)
	ON_COMMAND(ID_FILE_EXPORTALL, &CVol3tronDlg::OnFileExportall)
	ON_COMMAND(ID_FILE_EXPORTALL_TEXT, &CVol3tronDlg::OnFileExportallText)
	ON_COMMAND(ID_FILE_EXPORTALL_PDF, &CVol3tronDlg::OnFileExportallPdf)
	ON_COMMAND(ID_FILE_EXPORTALL_JSON, &CVol3tronDlg::OnFileExportallJson)
	ON_COMMAND(ID_RUN_RUNPLUGIN, &CVol3tronDlg::OnRunRunplugin)
	ON_COMMAND(ID_RUN_CANCEL, &CVol3tronDlg::OnRunCancel)
	ON_COMMAND(ID_VIEW_CLEARHISTORY, &CVol3tronDlg::OnViewClearhistory)
	ON_COMMAND(ID_SETTINGS_OPEN, &CVol3tronDlg::OnSettingsOpen)
	ON_COMMAND(ID_TOOLS_PLUGINS, &CVol3tronDlg::OnToolsPlugins)
	ON_COMMAND(ID_TOOLS_CHECKENV, &CVol3tronDlg::OnToolsCheckenv)
	ON_COMMAND(ID_APP_ABOUT, &CVol3tronDlg::OnAppAbout)
	ON_COMMAND(ID_APP_EXIT, &CVol3tronDlg::OnAppExit)
	ON_COMMAND(ID_TAB_CLOSE, &CVol3tronDlg::OnTabClose)
	ON_COMMAND(ID_HELP_CHECKFORUPDATES, &CVol3tronDlg::OnHelpCheckforupdates)
	ON_COMMAND(ID_HELP_VISITGITHUB, &CVol3tronDlg::OnHelpVisitgithub)
	ON_COMMAND(ID_RUN_RUNALLZIP, &CVol3tronDlg::OnRunRunallzip)
	ON_COMMAND(ID_TOOLS_CLEARCACHE, &CVol3tronDlg::OnToolsClearcache)
	ON_COMMAND_RANGE(ID_FILE_RECENT_BASE, ID_FILE_RECENT_BASE + ID_FILE_RECENT_MAX_COUNT - 1, &CVol3tronDlg::OnRecentImage)
	ON_MESSAGE(CProcessRunner::WM_RUN_COMPLETE, &CVol3tronDlg::OnRunComplete)
	ON_MESSAGE(CHttpDownloader::WM_DOWNLOAD_COMPLETE, &CVol3tronDlg::OnDownloadComplete)
END_MESSAGE_MAP()

BOOL CVol3tronDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
	SetIcon(m_hIcon, TRUE);
	SetIcon(m_hIcon, FALSE);

	// Vol3tron is only built and tested against Windows 10/11 - the Common
	// Controls theming, cue banners, and AlphaBlend usage throughout its UI
	// can behave differently (or not at all) on Windows 7 and earlier, so
	// say so upfront rather than let it surface later as a confusing/unclear
	// rendering glitch or crash.
	if (SystemInfoUtil::IsLegacyUnsupportedOS())
	{
		AfxMessageBox(_T("Vol3tron is built and tested for Windows 10 and 11.\r\n\r\n")
			_T("You appear to be running an older version of Windows (7 or earlier). It may still run, ")
			_T("but expect possible rendering glitches or unexpected errors that don't happen on a ")
			_T("supported version."), MB_ICONWARNING);
	}

	m_appSettings.Load();

	m_comboPlatform.AddString(_T("All Platforms"));
	m_comboPlatform.AddString(_T("Windows"));
	m_comboPlatform.AddString(_T("Linux"));
	m_comboPlatform.AddString(_T("macOS"));
	m_comboPlatform.SetCurSel(0);

	PopulatePluginCombo();

	m_listHistory.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
	m_listHistory.InsertColumn(0, _T("Time"), LVCFMT_LEFT, 70);
	m_listHistory.InsertColumn(1, _T("Image"), LVCFMT_LEFT, 130);
	m_listHistory.InsertColumn(2, _T("Plugin"), LVCFMT_LEFT, 170);
	m_listHistory.InsertColumn(3, _T("Args"), LVCFMT_LEFT, 90);
	m_listHistory.InsertColumn(4, _T("Duration"), LVCFMT_LEFT, 60);
	m_listHistory.InsertColumn(5, _T("Status"), LVCFMT_LEFT, 70);

	// Custom-drawn tabs (see OnTcnCustomdrawTabResults) need theming off on
	// this control, otherwise the themed tab background paints over our
	// colors regardless of what NM_CUSTOMDRAW returns.
	SetWindowTheme(m_tabResults.GetSafeHwnd(), L"", L"");

	{
		LOGFONT lf = {};
		m_tabResults.GetFont()->GetLogFont(&lf);
		lf.lfWeight = FW_BOLD;
		m_tabBoldFont.CreateFontIndirect(&lf);
	}
	m_tabResults.SetItemSize(CSize(-1, 28));

	// Run is the one button that matters most on this screen - bold it so it
	// stands out from Cancel/Settings next to it.
	{
		CWnd* pRunBtn = GetDlgItem(IDC_BTN_RUN);
		LOGFONT lf = {};
		pRunBtn->GetFont()->GetLogFont(&lf);
		lf.lfWeight = FW_BOLD;
		m_runButtonBoldFont.CreateFontIndirect(&lf);
		pRunBtn->SetFont(&m_runButtonBoldFont);
	}

	// Hint text shown only while each field is empty (Win32's native
	// placeholder equivalent) - disappears the moment there's real content,
	// same as an HTML input's placeholder attribute. bDrawFocused=TRUE keeps
	// it showing while focused-but-empty (matching real placeholder
	// behavior). Memory image uses a custom-drawn overlay instead
	// (CPlaceholderEditCtrl): EM_SETCUEBANNER never draws once ES_READONLY is
	// set, confirmed by testing, and that field is deliberately read-only
	// (populated only via Browse).
	m_editImage.SetPlaceholderText(_T("Click Browse... to choose a memory image"));
	GetDlgItem(IDC_EDIT_ARGS)->SendMessage(EM_SETCUEBANNER, (WPARAM)TRUE,
		(LPARAM)_T("e.g. --pid 1234"));
	GetDlgItem(IDC_EDIT_FILTER)->SendMessage(EM_SETCUEBANNER, (WPARAM)TRUE,
		(LPARAM)_T("Type to filter results..."));
	{
		// The plugin combo is CBS_DROPDOWN (editable), which has a real Edit
		// control embedded in it - EM_SETCUEBANNER only works sent directly
		// to that, not to the combo box itself.
		COMBOBOXINFO cbi = { sizeof(COMBOBOXINFO) };
		if (GetComboBoxInfo(m_comboPlugin.GetSafeHwnd(), &cbi) && cbi.hwndItem != NULL)
		{
			::SendMessage(cbi.hwndItem, EM_SETCUEBANNER, (WPARAM)TRUE,
				(LPARAM)_T("e.g. windows.pslist.PsList"));
		}
	}

	m_tabResults.GetClientRect(&m_tabDisplayRect);
	m_tabResults.AdjustRect(FALSE, &m_tabDisplayRect);

	CaptureLayoutMetrics();

	// Launch at the enforced minimum rather than the much larger .rc-designed
	// canvas size (which only exists to give every control room in the
	// resource editor) - LayoutControls() (triggered by this resize, same as
	// any user-initiated one) already reflows everything correctly down to
	// that size.
	SetWindowPos(NULL, 0, 0, 800, 600, SWP_NOMOVE | SWP_NOZORDER);
	CenterWindow();

	// Fills the otherwise-empty tab area before any plugin has been run,
	// so a fresh launch doesn't look like a blank/broken window. Hidden as
	// soon as the first result tab appears (see UpdateWelcomePanelVisibility).
	{
		CString welcomeText;
		welcomeText.Format(
			_T("Vol3tron %hs\r\n")
			_T("Volatility 3 GUI\r\n")
			_T("\r\n")
			_T("Operating System: %s\r\n")
			_T("\r\n")
			_T("Choose a memory image and a plugin above, then click Run.\r\n")
			_T("Results will appear here, one tab per run."),
			VER_FILEVERSION_STR, (LPCTSTR)SystemInfoUtil::GetOSDisplayString());

		m_welcomePanel.Create(welcomeText, WS_CHILD | WS_VISIBLE | SS_CENTER | SS_NOPREFIX,
			m_tabDisplayRect, &m_tabResults, IDC_STATIC);
	}

	UpdateRunButtonsState(false);
	m_progressPlatform.ShowWindow(SW_HIDE);
	SetStatusText(_T("Ready. Choose a memory image and a plugin, then click Run."));

	srand(GetTickCount());
	SetTimer(kIdleTipTimerId, kIdleTipTickMs, nullptr);

	StartEnvironmentChecks(true);

	if (m_appSettings.checkForUpdatesOnStartup)
		StartUpdateCheck(true);

	LoadRecentImages();
	RebuildRecentImagesMenu();

	return TRUE;
}

void CVol3tronDlg::PopulatePluginCombo()
{
	m_comboPlugin.ResetContent();
	for (const CString& plugin : PluginCatalog::GetPluginsForOS(GetSelectedPlatform()))
		m_comboPlugin.AddString(plugin);
}

PluginCatalog::TargetOS CVol3tronDlg::GetSelectedPlatform() const
{
	switch (m_comboPlatform.GetCurSel())
	{
	case 1: return PluginCatalog::TargetOS::Windows;
	case 2: return PluginCatalog::TargetOS::Linux;
	case 3: return PluginCatalog::TargetOS::Mac;
	default: return PluginCatalog::TargetOS::All;
	}
}

void CVol3tronDlg::OnCbnSelchangeComboPlatform()
{
	PopulatePluginCombo();
	m_comboPlugin.SetWindowText(_T(""));
}

void CVol3tronDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this);
		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

HCURSOR CVol3tronDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}

void CVol3tronDlg::OnDestroy()
{
	KillTimer(kIdleTipTimerId);

	if (m_activeRunId != 0)
		CProcessRunner::Cancel(m_activeRunId);

	for (auto& tab : m_tabs)
	{
		tab->pList->DestroyWindow();
		delete tab->pList;
	}
	m_tabs.clear();

	CDialogEx::OnDestroy();
}

void CVol3tronDlg::OnGetMinMaxInfo(MINMAXINFO* lpMMI)
{
	lpMMI->ptMinTrackSize.x = 800;
	lpMMI->ptMinTrackSize.y = 600;
	CDialogEx::OnGetMinMaxInfo(lpMMI);
}

void CVol3tronDlg::OnLButtonDown(UINT nFlags, CPoint point)
{
	// WM_LBUTTONDOWN only reaches the dialog itself when the click isn't
	// over any child control, so this only fires on blank/background area -
	// hand it to the same system move loop a real title-bar drag uses, so
	// the window can be dragged from anywhere, not just the caption.
	ReleaseCapture();
	SendMessage(WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);

	CDialogEx::OnLButtonDown(nFlags, point);
}

void CVol3tronDlg::OnSize(UINT nType, int cx, int cy)
{
	CDialogEx::OnSize(nType, cx, cy);
	if (nType == SIZE_MINIMIZED)
		return;
	if (!::IsWindow(m_tabResults.GetSafeHwnd()))
		return;
	LayoutControls();
}

void CVol3tronDlg::CaptureLayoutMetrics()
{
	CRect client;
	GetClientRect(&client);

	CRect tabRc;
	m_tabResults.GetWindowRect(&tabRc);
	ScreenToClient(&tabRc);

	m_bottomReserve = client.bottom - tabRc.bottom;

	CRect rc;
	GetDlgItem(IDC_STATIC_HISTORY_LABEL)->GetWindowRect(&rc);
	ScreenToClient(&rc);
	m_historyLabelX = rc.left;
	m_historyLabelOffsetY = rc.top - tabRc.bottom;

	GetDlgItem(IDC_BTN_CLOSETAB)->GetWindowRect(&rc);
	ScreenToClient(&rc);
	m_closeTabOffsetY = rc.top - tabRc.bottom;

	GetDlgItem(IDC_LIST_HISTORY)->GetWindowRect(&rc);
	ScreenToClient(&rc);
	m_historyListOffsetY = rc.top - tabRc.bottom;
	m_historyListHeight = rc.Height();

	CRect statusRc;
	GetDlgItem(IDC_STATIC_STATUS)->GetWindowRect(&statusRc);
	ScreenToClient(&statusRc);
	m_statusOffsetY = statusRc.top - tabRc.bottom;
	m_statusHeight = statusRc.Height();

	GetDlgItem(IDC_PROGRESS_RUN)->GetWindowRect(&rc);
	ScreenToClient(&rc);
	m_progressBarWidth = rc.Width();
	m_statusProgressGap = rc.left - statusRc.right;

	// Top row: one shared right margin, plus the gap within each
	// horizontally-chained pair of controls, all measured from however the
	// .rc template actually renders rather than guessed pixel constants.
	CRect browseRc, imageEditRc, settingsRc, cancelRc, runRc, argsEditRc;
	GetDlgItem(IDC_BTN_BROWSE)->GetWindowRect(&browseRc);
	ScreenToClient(&browseRc);
	GetDlgItem(IDC_EDIT_IMAGE)->GetWindowRect(&imageEditRc);
	ScreenToClient(&imageEditRc);
	GetDlgItem(IDC_BTN_SETTINGS)->GetWindowRect(&settingsRc);
	ScreenToClient(&settingsRc);
	GetDlgItem(IDC_BTN_CANCEL)->GetWindowRect(&cancelRc);
	ScreenToClient(&cancelRc);
	GetDlgItem(IDC_BTN_RUN)->GetWindowRect(&runRc);
	ScreenToClient(&runRc);
	GetDlgItem(IDC_EDIT_ARGS)->GetWindowRect(&argsEditRc);
	ScreenToClient(&argsEditRc);

	m_rightMargin = client.right - browseRc.right;
	m_imageEditGap = browseRc.left - imageEditRc.right;
	m_settingsCancelGap = settingsRc.left - cancelRc.right;
	m_cancelRunGap = cancelRc.left - runRc.right;
	m_runArgsEditGap = runRc.left - argsEditRc.right;
}

void CVol3tronDlg::LayoutControls()
{
	CRect client;
	GetClientRect(&client);

	CWnd* pBrowse = GetDlgItem(IDC_BTN_BROWSE);
	CWnd* pImageEdit = GetDlgItem(IDC_EDIT_IMAGE);
	CWnd* pRun = GetDlgItem(IDC_BTN_RUN);
	CWnd* pCancel = GetDlgItem(IDC_BTN_CANCEL);
	CWnd* pSettings = GetDlgItem(IDC_BTN_SETTINGS);
	CWnd* pArgsEdit = GetDlgItem(IDC_EDIT_ARGS);
	CWnd* pCloseTab = GetDlgItem(IDC_BTN_CLOSETAB);
	CWnd* pHistoryLabel = GetDlgItem(IDC_STATIC_HISTORY_LABEL);
	CWnd* pHistoryList = GetDlgItem(IDC_LIST_HISTORY);
	CWnd* pStatus = GetDlgItem(IDC_STATIC_STATUS);
	CWnd* pProgress = GetDlgItem(IDC_PROGRESS_RUN);
	CWnd* pBanner = GetDlgItem(IDC_STATIC_BANNER);

	if (pBrowse == nullptr)
		return;

	CRect rc;

	// Only the width tracks the window; height and position stay exactly as
	// designed, so the banner's own left-anchored bitmap never moves or
	// rescales - just the plain white fill to its right grows or shrinks.
	// Unlike every other control, the banner spans the full client width
	// edge-to-edge (no left/right margin), so it reads as a real header.
	pBanner->GetWindowRect(&rc);
	ScreenToClient(&rc);
	pBanner->SetWindowPos(NULL, 0, 0, AtLeast(20, client.right), rc.Height(),
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOCOPYBITS);

	pBrowse->GetWindowRect(&rc);
	ScreenToClient(&rc);
	int browseX = client.right - m_rightMargin - rc.Width();
	pBrowse->SetWindowPos(NULL, browseX, rc.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

	pImageEdit->GetWindowRect(&rc);
	ScreenToClient(&rc);
	pImageEdit->SetWindowPos(NULL, 0, 0, AtLeast(20, browseX - m_imageEditGap - rc.left), rc.Height(),
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOCOPYBITS);

	pSettings->GetWindowRect(&rc);
	ScreenToClient(&rc);
	int settingsX = client.right - m_rightMargin - rc.Width();
	pSettings->SetWindowPos(NULL, settingsX, rc.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

	pCancel->GetWindowRect(&rc);
	ScreenToClient(&rc);
	int cancelX = settingsX - m_settingsCancelGap - rc.Width();
	pCancel->SetWindowPos(NULL, cancelX, rc.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

	pRun->GetWindowRect(&rc);
	ScreenToClient(&rc);
	int runX = cancelX - m_cancelRunGap - rc.Width();
	pRun->SetWindowPos(NULL, runX, rc.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

	pArgsEdit->GetWindowRect(&rc);
	ScreenToClient(&rc);
	pArgsEdit->SetWindowPos(NULL, 0, 0, AtLeast(20, runX - m_runArgsEditGap - rc.left), rc.Height(),
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOCOPYBITS);

	CRect tabRc;
	m_tabResults.GetWindowRect(&tabRc);
	ScreenToClient(&tabRc);
	int newTabBottom = client.bottom - m_bottomReserve;
	int newTabHeight = AtLeast(60, newTabBottom - tabRc.top);
	int newTabWidth = AtLeast(60, client.right - m_rightMargin - tabRc.left);
	m_tabResults.SetWindowPos(NULL, 0, 0, newTabWidth, newTabHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOCOPYBITS);

	m_tabResults.GetClientRect(&m_tabDisplayRect);
	m_tabResults.AdjustRect(FALSE, &m_tabDisplayRect);
	for (auto& tab : m_tabs)
		tab->pList->MoveWindow(&m_tabDisplayRect);
	if (::IsWindow(m_welcomePanel.GetSafeHwnd()))
		m_welcomePanel.MoveWindow(&m_tabDisplayRect);

	// tabRc.top + newTabHeight rather than newTabBottom, so this still lines
	// up correctly in the (rare) case AtLeast() clamped the tab height.
	int actualTabBottom = tabRc.top + newTabHeight;

	pHistoryLabel->SetWindowPos(NULL, m_historyLabelX, actualTabBottom + m_historyLabelOffsetY, 0, 0,
		SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

	pCloseTab->GetWindowRect(&rc);
	ScreenToClient(&rc);
	pCloseTab->SetWindowPos(NULL, client.right - m_rightMargin - rc.Width(), actualTabBottom + m_closeTabOffsetY, 0, 0,
		SWP_NOSIZE | SWP_NOZORDER);

	pHistoryList->GetWindowRect(&rc);
	ScreenToClient(&rc);
	int historyListTop = actualTabBottom + m_historyListOffsetY;
	pHistoryList->SetWindowPos(NULL, rc.left, historyListTop,
		AtLeast(60, client.right - m_rightMargin - rc.left), m_historyListHeight, SWP_NOZORDER | SWP_NOCOPYBITS);

	pProgress->GetWindowRect(&rc);
	ScreenToClient(&rc);
	int statusTop = actualTabBottom + m_statusOffsetY;
	int progressLeft = client.right - m_rightMargin - m_progressBarWidth;
	pProgress->SetWindowPos(NULL, progressLeft, statusTop, m_progressBarWidth, m_statusHeight, SWP_NOZORDER | SWP_NOCOPYBITS);

	pStatus->GetWindowRect(&rc);
	ScreenToClient(&rc);
	pStatus->SetWindowPos(NULL, rc.left, statusTop,
		AtLeast(60, progressLeft - m_statusProgressGap - rc.left), m_statusHeight, SWP_NOZORDER | SWP_NOCOPYBITS);

	// Repositioning this many siblings in one pass can leave stale pixels
	// where a shrunk/moved control used to be, since each SetWindowPos only
	// repaints its own control - the background it vacated isn't anyone's
	// responsibility to erase. Force a full repaint so what's on screen
	// always matches the geometry just computed above.
	Invalidate();
	UpdateWindow();
}

void CVol3tronDlg::UpdateWelcomePanelVisibility()
{
	m_welcomePanel.ShowWindow(m_tabs.empty() ? SW_SHOW : SW_HIDE);
}

void CVol3tronDlg::UpdateRunButtonsState(bool running)
{
	GetDlgItem(IDC_BTN_RUN)->EnableWindow(!running);
	GetDlgItem(IDC_BTN_CANCEL)->EnableWindow(running);

	// Volatility's own progress output goes to unparsed stderr (see README),
	// so there's no real percentage to show - a marquee is the honest
	// indicator that a run is in flight rather than the UI having hung,
	// especially for slower plugins/large images.
	m_progressRun.SetMarquee(running ? TRUE : FALSE, 30);
	m_progressRun.ShowWindow(running ? SW_SHOW : SW_HIDE);
}

void CVol3tronDlg::SetStatusText(const CString& text)
{
	// The single choke point every "real" status message passes through -
	// recording the tick here is what lets OnTimer/AdvanceIdleTip know a
	// message just landed and give it a few seconds to actually be read
	// before an idle tip is allowed to scroll over it.
	m_lastStatusChangeTick = GetTickCount();
	m_showingIdleTip = false;
	SetDlgItemText(IDC_STATIC_STATUS, text);
}

void CVol3tronDlg::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == kIdleTipTimerId)
	{
		bool idle = m_activeRunId == 0 && (GetTickCount() - m_lastStatusChangeTick) >= kIdleTipDelayMs;
		if (idle)
		{
			if (!m_showingIdleTip)
			{
				PickNextIdleTip();
				m_showingIdleTip = true;
				m_tipScrollOffset = 0;
			}
			AdvanceIdleTip();
		}
	}

	CDialogEx::OnTimer(nIDEvent);
}

void CVol3tronDlg::PickNextIdleTip()
{
	const int count = static_cast<int>(sizeof(kIdleTips) / sizeof(kIdleTips[0]));
	int index = m_lastTipIndex;
	if (count > 1)
	{
		while (index == m_lastTipIndex)
			index = rand() % count;
	}
	else
	{
		index = 0;
	}
	m_lastTipIndex = index;
	m_currentTip = kIdleTips[index];
}

void CVol3tronDlg::AdvanceIdleTip()
{
	CWnd* pStatus = GetDlgItem(IDC_STATIC_STATUS);
	if (pStatus == nullptr)
		return;

	CRect rc;
	pStatus->GetClientRect(&rc);
	int visiblePx = AtLeast(0, rc.Width() - 8);

	// A gap of spaces between repeats reads as a continuous ticker rather
	// than the same line abruptly restarting.
	CString loop = m_currentTip + _T("     ");
	int loopLen = loop.GetLength();

	CClientDC dc(pStatus);
	CFont* pOldFont = dc.SelectObject(pStatus->GetFont());

	// Keep pulling characters from the (indefinitely repeating) loop until
	// the status bar's *current* width is filled, rather than stopping
	// after one fixed-length cycle - a hard cap there meant widening the
	// window (more room for a second/third repeat of the tip) just left the
	// extra space blank instead of actually using it, which is what read as
	// the marquee "not following" a resize.
	const int kMaxChars = 1000; // safety cap, not a normal limit - even a very wide/multi-monitor window won't reach this
	int start = m_tipScrollOffset % loopLen;
	CString window;
	for (int i = 0; i < kMaxChars; ++i)
	{
		CString candidate = window + loop[(start + i) % loopLen];
		if (dc.GetTextExtent(candidate).cx > visiblePx)
			break;
		window = candidate;
	}

	dc.SelectObject(pOldFont);

	SetDlgItemText(IDC_STATIC_STATUS, window);
	++m_tipScrollOffset;
}

void CVol3tronDlg::BrowseForImage()
{
	CFileDialog dlg(TRUE, NULL, NULL, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
		_T("Memory Images (*.raw;*.mem;*.dmp;*.vmem;*.img;*.bin;*.lime)|")
		_T("*.raw;*.mem;*.dmp;*.vmem;*.img;*.bin;*.lime|All Files (*.*)|*.*||"), this);
	if (dlg.DoModal() == IDOK)
	{
		m_imagePath = dlg.GetPathName();
		SetDlgItemText(IDC_EDIT_IMAGE, m_imagePath);
		AddRecentImage(m_imagePath);
		StartPlatformDetection();
		MaybePromptAutoAnalyze();
	}
}

void CVol3tronDlg::MaybePromptAutoAnalyze()
{
	if (!m_appSettings.autoAnalyzePrompt || m_activeRunId != 0)
		return;

	static const TCHAR kAutoAnalyzePlugin[] = _T("windows.info.Info");

	CString msg;
	msg.Format(_T("Run %s now for a quick sanity check on this image?\r\n\r\n")
		_T("(Turn this prompt off anytime in Settings.)"), kAutoAnalyzePlugin);
	if (AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	int runId = m_nextRunId++;
	CString cmd = BuildCommandLine(runId, kAutoAnalyzePlugin, CString());
	StartRun(runId, kAutoAnalyzePlugin, CString(), cmd);
}

void CVol3tronDlg::StartPlatformDetection()
{
	if (!m_appSettings.autoDetectPlatform || m_imagePath.IsEmpty())
		return;

	// A prior detection for a previously-loaded image may still be in
	// flight (e.g. the user loaded a second image before the first one's
	// scan finished) - cancel it rather than leaving two runs sharing the
	// same reserved runId.
	if (m_platformDetectPending)
		CProcessRunner::Cancel(kPlatformDetectRunId);

	m_platformDetectPending = true;

	// The main run marquee (m_progressRun) is reserved for a real,
	// user-visible plugin run and toggles Run/Cancel's enabled state -
	// detection happens alongside whatever else the user is doing, so it
	// gets its own small marquee next to the Platform combo instead,
	// otherwise this background check was easy to miss entirely.
	m_progressPlatform.SetMarquee(TRUE, 30);
	m_progressPlatform.ShowWindow(SW_SHOW);
	SetStatusText(_T("Detecting platform..."));

	CString cmd = BuildCommandLine(kPlatformDetectRunId, _T("banners.Banners"), CString());
	CProcessRunner::Run(this, kPlatformDetectRunId, cmd);
}

void CVol3tronDlg::HandlePlatformDetectionResult(const CProcessRunner::Result& result)
{
	m_platformDetectPending = false;
	m_progressPlatform.SetMarquee(FALSE, 0);
	m_progressPlatform.ShowWindow(SW_HIDE);

	if (result.launchFailed || result.cancelled || result.exitCode != 0)
		return; // Best-effort background check - stay quiet on any failure.

	// banners.Banners only positively identifies Linux/Mac (it scans for
	// their kernel version banner strings); it has no equivalent signal for
	// Windows, so no banner found is treated as Windows - this tool's most
	// common case - rather than left ambiguous.
	CString output = result.stdOut;
	output.MakeLower();

	int newSel;
	LPCTSTR detectedName;
	if (output.Find(_T("linux")) >= 0)
	{
		newSel = 2;
		detectedName = _T("Linux");
	}
	else if (output.Find(_T("darwin")) >= 0 || output.Find(_T("mac os")) >= 0)
	{
		newSel = 3;
		detectedName = _T("macOS");
	}
	else
	{
		newSel = 1;
		detectedName = _T("Windows");
	}

	if (m_comboPlatform.GetCurSel() != newSel)
	{
		m_comboPlatform.SetCurSel(newSel);
		OnCbnSelchangeComboPlatform();
	}

	// Always report the outcome, even when the selection didn't need to
	// change - otherwise the status bar is left showing the stale
	// "Detecting platform..." message with nothing to say it's done.
	SetStatusText(CString(_T("Detected platform: ")) + detectedName);
}

void CVol3tronDlg::LoadRecentImages()
{
	m_recentImages.clear();
	CWinApp* app = AfxGetApp();
	int count = app->GetProfileInt(_T("RecentImages"), _T("Count"), 0);
	count = (std::min)(count, ID_FILE_RECENT_MAX_COUNT);
	for (int i = 0; i < count; ++i)
	{
		CString key;
		key.Format(_T("Image%d"), i);
		CString path = app->GetProfileString(_T("RecentImages"), key, _T(""));
		if (!path.IsEmpty())
			m_recentImages.push_back(path);
	}
}

void CVol3tronDlg::SaveRecentImages()
{
	CWinApp* app = AfxGetApp();
	app->WriteProfileInt(_T("RecentImages"), _T("Count"), static_cast<int>(m_recentImages.size()));
	for (size_t i = 0; i < m_recentImages.size(); ++i)
	{
		CString key;
		key.Format(_T("Image%d"), static_cast<int>(i));
		app->WriteProfileString(_T("RecentImages"), key, m_recentImages[i]);
	}
}

void CVol3tronDlg::AddRecentImage(const CString& path)
{
	for (size_t i = 0; i < m_recentImages.size(); ++i)
	{
		if (m_recentImages[i].CompareNoCase(path) == 0)
		{
			m_recentImages.erase(m_recentImages.begin() + i);
			break;
		}
	}
	m_recentImages.insert(m_recentImages.begin(), path);
	if (static_cast<int>(m_recentImages.size()) > ID_FILE_RECENT_MAX_COUNT)
		m_recentImages.resize(ID_FILE_RECENT_MAX_COUNT);

	SaveRecentImages();
	RebuildRecentImagesMenu();
}

void CVol3tronDlg::RebuildRecentImagesMenu()
{
	CMenu* pMainMenu = GetMenu();
	if (pMainMenu == nullptr)
		return;

	// Position, not lookup-by-ID: File's own structure (Open Image, then
	// this submenu) is fixed at design time in Vol3tron.rc, and looking the
	// submenu up by an ID inside it would break the moment this method first
	// replaces the placeholder item with real entries.
	CMenu* pFileMenu = pMainMenu->GetSubMenu(0);
	if (pFileMenu == nullptr)
		return;
	CMenu* pRecentMenu = pFileMenu->GetSubMenu(1);
	if (pRecentMenu == nullptr)
		return;

	while (pRecentMenu->GetMenuItemCount() > 0)
		pRecentMenu->RemoveMenu(0, MF_BYPOSITION);

	if (m_recentImages.empty())
	{
		pRecentMenu->AppendMenu(MF_STRING | MF_GRAYED, ID_FILE_RECENT_PLACEHOLDER, _T("(none yet)"));
		return;
	}

	for (size_t i = 0; i < m_recentImages.size(); ++i)
	{
		// Truncate very long paths from the middle - the drive/start and the
		// filename/end are what actually distinguish entries in practice,
		// and an untruncated full path can make the menu absurdly wide.
		CString display = m_recentImages[i];
		const int kMaxLen = 80;
		if (display.GetLength() > kMaxLen)
		{
			const int kKeepEnd = 40;
			int keepStart = kMaxLen - kKeepEnd - 3;
			display = display.Left(keepStart) + _T("...") + display.Right(kKeepEnd);
		}
		// '&' isn't meaningful in a file path, but is a menu mnemonic escape
		// character - an unescaped one would vanish (or misplace an underline).
		display.Replace(_T("&"), _T("&&"));

		CString label;
		label.Format(_T("&%d %s"), static_cast<int>((i + 1) % 10), (LPCTSTR)display);
		pRecentMenu->AppendMenu(MF_STRING, ID_FILE_RECENT_BASE + static_cast<UINT>(i), label);
	}
}

void CVol3tronDlg::OnRecentImage(UINT id)
{
	size_t index = id - ID_FILE_RECENT_BASE;
	if (index >= m_recentImages.size())
		return;

	CString path = m_recentImages[index];
	if (GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES)
	{
		AfxMessageBox(_T("That image can no longer be found:\r\n") + path +
			_T("\r\n\r\nRemoving it from Recent Images."), MB_ICONWARNING);
		m_recentImages.erase(m_recentImages.begin() + index);
		SaveRecentImages();
		RebuildRecentImagesMenu();
		return;
	}

	m_imagePath = path;
	SetDlgItemText(IDC_EDIT_IMAGE, m_imagePath);
	AddRecentImage(m_imagePath); // Moves it to the front of the list.
	StartPlatformDetection();
	MaybePromptAutoAnalyze();
}

void CVol3tronDlg::OnToolsClearcache()
{
	if (AfxMessageBox(_T("Delete all cached plugin results?\r\n\r\n")
		_T("This can't be undone - future runs will re-invoke Volatility as usual."),
		MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	ResultCache::ClearAll();
	SetStatusText(_T("Result cache cleared."));
}

void CVol3tronDlg::OnBnClickedBtnBrowse() { BrowseForImage(); }
void CVol3tronDlg::OnFileOpenimage() { BrowseForImage(); }

CString CVol3tronDlg::BuildCommandLine(int runId, const CString& plugin, const CString& extraArgs,
	const CString& dumpDirOverride) const
{
	CString cmd;
	if (m_appSettings.useVolExecutable)
	{
		cmd.Format(_T("\"%s\""), (LPCTSTR)m_appSettings.volExePath);
	}
	else
	{
		cmd.Format(_T("\"%s\" \"%s\""), (LPCTSTR)m_appSettings.scriptPythonPath,
			(LPCTSTR)m_appSettings.volScriptPath);
	}

	if (!m_appSettings.symbolPath.IsEmpty())
	{
		CString piece;
		piece.Format(_T(" -s \"%s\""), (LPCTSTR)m_appSettings.symbolPath);
		cmd += piece;
	}

	// Enabled third-party plugins live in per-plugin folders under the
	// plugin store; Volatility scans each one recursively via -p. Loaded
	// fresh on every run so a change made in the Plugin Manager takes
	// effect immediately, without needing to restart Vol3tron.
	CString pluginDirs = PluginStore::BuildEnabledPluginDirsArg(PluginStore::LoadManifest());
	if (!pluginDirs.IsEmpty())
	{
		CString piece;
		piece.Format(_T(" -p \"%s\""), (LPCTSTR)pluginDirs);
		cmd += piece;
	}

	CString imgPiece;
	imgPiece.Format(_T(" -f \"%s\" -r csv"), (LPCTSTR)m_imagePath);
	cmd += imgPiece;

	// Plugins that dump files (dumpfiles, procdump, moddump, ...) write into
	// whatever -o points at, defaulting to Vol3tron's own working directory
	// if omitted. Give every run its own timestamped subfolder under the
	// configured dump directory so dumped files land somewhere dedicated and
	// don't collide between runs - unless the caller already picked a
	// specific folder for this exact run (e.g. "Dump Process" from a result
	// row's context menu), in which case use that folder directly with no
	// extra subfolder nesting, since the whole point was letting the user
	// choose exactly where it lands.
	CString outDir;
	if (!dumpDirOverride.IsEmpty())
	{
		outDir = dumpDirOverride;
		PluginStore::EnsureDirectoryExists(outDir);
	}
	else
	{
		CString dumpRoot = m_appSettings.dumpOutputDir;
		dumpRoot.Trim();
		if (!dumpRoot.IsEmpty())
		{
			CString timestamp = PluginStore::CurrentIsoTimestamp().Mid(0, 19);
			timestamp.Replace(_T(':'), _T('-'));

			outDir.Format(_T("%s\\%s_run%d_%s"), (LPCTSTR)dumpRoot,
				(LPCTSTR)timestamp, runId, (LPCTSTR)plugin);
			PluginStore::EnsureDirectoryExists(outDir);
		}
	}

	if (!outDir.IsEmpty())
	{
		CString outPiece;
		outPiece.Format(_T(" -o \"%s\""), (LPCTSTR)outDir);
		cmd += outPiece;
	}

	CString extraGlobal = m_appSettings.extraGlobalArgs;
	extraGlobal.Trim();
	if (!extraGlobal.IsEmpty())
	{
		cmd += _T(" ");
		cmd += extraGlobal;
	}

	cmd += _T(" ");
	cmd += plugin;

	CString trimmedExtra = extraArgs;
	trimmedExtra.Trim();
	if (!trimmedExtra.IsEmpty())
	{
		cmd += _T(" ");
		cmd += trimmedExtra;
	}

	return cmd;
}

void CVol3tronDlg::OnBnClickedBtnRun() { OnRunRunplugin(); }

void CVol3tronDlg::OnRunRunplugin()
{
	if (m_activeRunId != 0)
	{
		AfxMessageBox(_T("A plugin is already running. Cancel it first."));
		return;
	}

	if (m_imagePath.IsEmpty())
	{
		AfxMessageBox(_T("Choose a memory image first."));
		return;
	}

	CString plugin;
	m_comboPlugin.GetWindowText(plugin);
	plugin.Trim();
	if (plugin.IsEmpty())
	{
		AfxMessageBox(_T("Choose or type a plugin name (e.g. windows.pslist.PsList)."));
		return;
	}

	CString extraArgs;
	GetDlgItemText(IDC_EDIT_ARGS, extraArgs);
	extraArgs.Trim();

	int runId = m_nextRunId++;
	CString cmd = BuildCommandLine(runId, plugin, extraArgs);
	StartRun(runId, plugin, extraArgs, cmd);
}

void CVol3tronDlg::OnRunRunallzip()
{
	if (m_activeRunId != 0)
	{
		AfxMessageBox(_T("A plugin is already running. Cancel it first."));
		return;
	}

	if (m_imagePath.IsEmpty())
	{
		AfxMessageBox(_T("Choose a memory image first."));
		return;
	}

	// Dump-oriented plugins have no per-run place to pick a PID or output
	// folder in a batch context, and would otherwise silently write files
	// into whatever the default dump directory happens to be - left out
	// here the same way ResultCache excludes them, on purpose.
	std::vector<CString> plugins;
	for (const CString& p : PluginCatalog::GetPluginsForOS(GetSelectedPlatform()))
	{
		CString lower = p;
		lower.MakeLower();
		if (lower.Find(_T("dump")) < 0)
			plugins.push_back(p);
	}

	if (plugins.empty())
	{
		AfxMessageBox(_T("No relevant plugins found for the selected platform."));
		return;
	}

	CString msg;
	msg.Format(_T("Run all %d relevant plugins against this image, one at a time?\r\n\r\n")
		_T("This can take a while for a large image. Plugins that dump files are skipped here - ")
		_T("use a result row's right-click \"Dump Process\" for those instead."),
		static_cast<int>(plugins.size()));
	if (AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	CBatchRunDlg dlg(this, plugins, this);
	dlg.DoModal();
}

void CVol3tronDlg::StartRun(int runId, const CString& plugin, const CString& extraArgs, const CString& cmd)
{
	m_pendingImagePath = m_imagePath;
	m_pendingPlugin = plugin;
	m_pendingArgs = extraArgs;

	CString cachedCsv;
	if (m_appSettings.cacheResultsEnabled && ResultCache::TryLoad(m_imagePath, plugin, extraArgs, cachedCsv))
	{
		// A cache hit never touches m_activeRunId/UpdateRunButtonsState(true)
		// or CProcessRunner - there's no real process in flight, so nothing
		// for Cancel to do and no marquee to show.
		bool hasRows = PopulateResultTabFromCsv(runId, cachedCsv);
		SetStatusText(hasRows ? _T("Loaded from cache.") : _T("Loaded from cache (no rows)."));
		AppendHistoryEntry(runId, m_imagePath, plugin, extraArgs, 0, _T("Cached"));
		return;
	}

	m_activeRunId = runId;
	m_runStartTick = GetTickCount();

	UpdateRunButtonsState(true);
	SetStatusText(_T("Running: ") + cmd);

	CProcessRunner::Run(this, runId, cmd);
}

void CVol3tronDlg::RunPidDump(int pid)
{
	if (m_activeRunId != 0)
	{
		AfxMessageBox(_T("A plugin is already running. Cancel it first."));
		return;
	}

	if (m_imagePath.IsEmpty())
	{
		AfxMessageBox(_T("Choose a memory image first."));
		return;
	}

	// Flags=0 (not OFN_FILEMUSTEXIST): the whole point is letting the user
	// pick a not-yet-existing folder too; BuildCommandLine creates it.
	CFolderPickerDialog dlg(m_appSettings.dumpOutputDir, 0, this);
	if (dlg.DoModal() != IDOK)
		return;

	CString outputFolder = dlg.GetPathName();

	CString extraArgs;
	extraArgs.Format(_T("--pid %d --dump"), pid);

	CString plugin = _T("windows.pslist.PsList");
	int runId = m_nextRunId++;
	CString cmd = BuildCommandLine(runId, plugin, extraArgs, outputFolder);
	StartRun(runId, plugin, extraArgs, cmd);
}

void CVol3tronDlg::OnBnClickedBtnCancel() { OnRunCancel(); }

void CVol3tronDlg::OnRunCancel()
{
	if (m_activeRunId != 0)
	{
		CProcessRunner::Cancel(m_activeRunId);
		SetStatusText(_T("Cancelling..."));
	}
}

LRESULT CVol3tronDlg::OnRunComplete(WPARAM wParam, LPARAM lParam)
{
	std::unique_ptr<CProcessRunner::Result> result(reinterpret_cast<CProcessRunner::Result*>(lParam));
	int runId = static_cast<int>(wParam);

	if (runId == kPythonCheckRunId) { HandlePythonCheckResult(*result); return 0; }
	if (runId == kVolatilityCheckRunId) { HandleVolatilityCheckResult(*result); return 0; }
	if (runId == kPipInstallRunId) { HandlePipInstallResult(*result); return 0; }
	if (runId == kPlatformDetectRunId) { HandlePlatformDetectionResult(*result); return 0; }

	DWORD durationMs = GetTickCount() - m_runStartTick;
	m_activeRunId = 0;
	UpdateRunButtonsState(false);

	CString status;
	if (result->launchFailed)
	{
		status = _T("Launch failed");
		SetStatusText(_T("Failed to launch: ") + result->launchError);
		AfxMessageBox(result->launchError);
	}
	else if (result->cancelled)
	{
		status = _T("Cancelled");
		SetStatusText(_T("Run cancelled."));
	}
	else if (result->exitCode != 0)
	{
		status = _T("Error");

		// Volatility imports every .py file under each -p directory before
		// running anything, so a broken third-party plugin can crash a run
		// that never even used it - and the resulting traceback (from deep
		// inside Volatility's own import machinery) doesn't obviously look
		// like a plugin problem unless you know to look for it. If the
		// plugin store's own path shows up in stderr, the crash almost
		// certainly traces back to one of the enabled plugins, not this run.
		CString hint;
		if (result->stdErr.Find(PluginStore::GetPluginsRootDir()) >= 0)
		{
			hint = _T("\r\n\r\nThis traceback mentions Vol3tron's third-party plugin store, so it likely ")
				_T("came from one of your enabled plugins (Tools > Manage Plugins) failing to load - ")
				_T("Volatility imports every enabled plugin before running any of them, so a broken one ")
				_T("can break every run, not just its own. Try disabling recently-added plugins and running again.");
		}
		else if (result->stdErr.Find(_T("the following arguments are required:")) >= 0)
		{
			// argparse's own message for a plugin-specific option Vol3tron has
			// no way to know or fill in automatically (e.g. windows.pedump.PEDump's
			// --base) - the fix is always the same: type it into Extra args.
			hint = _T("\r\n\r\nThis plugin needs additional argument(s) that Vol3tron doesn't set automatically ")
				_T("(see the required argument(s) named above) - add them to the \"Extra args\" field and run again.");
		}

		CString msg;
		msg.Format(_T("Plugin exited with code %lu.\r\n\r\n%s%s"), result->exitCode,
			result->stdErr.IsEmpty() ? _T("(no error output)") : (LPCTSTR)result->stdErr,
			(LPCTSTR)hint);
		SetStatusText(_T("Plugin exited with a non-zero exit code."));
		AfxMessageBox(msg);
	}
	else
	{
		status = _T("Success");
		SetStatusText(_T("Done."));
	}

	if (!result->launchFailed)
	{
		bool hasRows = PopulateResultTabFromCsv(runId, result->stdOut);
		if (!hasRows && result->exitCode == 0 && !result->cancelled)
			SetStatusText(_T("Plugin produced no rows."));

		// Only a clean, uncancelled run is trustworthy enough to cache -
		// ResultCache::Store itself also refuses anything that looks like it
		// writes files as a side effect (dumpfiles, procdump, moddump, --dump).
		if (m_appSettings.cacheResultsEnabled && result->exitCode == 0 && !result->cancelled)
			ResultCache::Store(m_pendingImagePath, m_pendingPlugin, m_pendingArgs, result->stdOut);
	}

	AppendHistoryEntry(runId, m_pendingImagePath, m_pendingPlugin, m_pendingArgs, durationMs, status);

	return 0;
}

bool CVol3tronDlg::PopulateResultTabFromCsv(int runId, const CString& csvText)
{
	std::vector<CsvUtil::CsvRow> parsedRows;
	CsvUtil::ParseDocument(csvText, parsedRows);

	if (parsedRows.empty())
		return false;

	ResultTab* tab = CreateResultTab(runId, m_pendingPlugin, m_pendingImagePath, m_pendingArgs);
	tab->headers.assign(parsedRows[0].begin(), parsedRows[0].end());
	tab->rows.assign(parsedRows.begin() + 1, parsedRows.end());
	SetupColumns(tab);
	PopulateListFromRows(tab, _T(""));

	CString labelWithCount;
	labelWithCount.Format(_T("%s (%d)"), (LPCTSTR)m_pendingPlugin, (int)tab->rows.size());
	int idx = static_cast<int>(m_tabs.size()) - 1;
	TCITEM item = {};
	item.mask = TCIF_TEXT;
	item.pszText = labelWithCount.GetBuffer(labelWithCount.GetLength());
	m_tabResults.SetItem(idx, &item);
	labelWithCount.ReleaseBuffer();
	return true;
}

CVol3tronDlg::ResultTab* CVol3tronDlg::CreateResultTab(int runId, const CString& plugin,
	const CString& imagePath, const CString& extraArgs)
{
	auto tab = std::make_unique<ResultTab>();
	tab->runId = runId;
	tab->plugin = plugin;
	tab->imagePath = imagePath;
	tab->extraArgs = extraArgs;

	// Insert the tab item first: with zero tabs, CTabCtrl::AdjustRect reports
	// no tab-strip row at all, so the display rect must be recomputed after
	// the control actually has at least one tab, or the results grid ends up
	// drawn over the tab strip.
	int newIndex = m_tabResults.GetItemCount();
	TCITEM item = {};
	item.mask = TCIF_TEXT;
	CString label = plugin;
	item.pszText = label.GetBuffer(label.GetLength());
	m_tabResults.InsertItem(newIndex, &item);
	label.ReleaseBuffer();

	m_tabResults.GetClientRect(&m_tabDisplayRect);
	m_tabResults.AdjustRect(FALSE, &m_tabDisplayRect);
	for (auto& existingTab : m_tabs)
		existingTab->pList->MoveWindow(&m_tabDisplayRect);

	int listId = m_nextListCtrlId++;
	CResultListCtrl* pList = new CResultListCtrl();
	pList->Create(WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
		m_tabDisplayRect, &m_tabResults, listId);
	pList->SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_HEADERDRAGDROP);
	pList->SetOwnerDialog(this);
	tab->pList = pList;

	m_tabs.push_back(std::move(tab));
	ResultTab* raw = m_tabs.back().get();

	UpdateWelcomePanelVisibility();
	SelectTab(newIndex);

	return raw;
}

void CVol3tronDlg::SetupColumns(ResultTab* tab)
{
	for (size_t c = 0; c < tab->headers.size(); ++c)
		tab->pList->InsertColumn(static_cast<int>(c), tab->headers[c], LVCFMT_LEFT, 130);
}

CVol3tronDlg::ResultTab* CVol3tronDlg::GetActiveTab()
{
	int sel = m_tabResults.GetCurSel();
	if (sel >= 0 && sel < static_cast<int>(m_tabs.size()))
		return m_tabs[sel].get();
	return nullptr;
}

CVol3tronDlg::ResultTab* CVol3tronDlg::FindTabByRunId(int runId)
{
	for (auto& tab : m_tabs)
	{
		if (tab->runId == runId)
			return tab.get();
	}
	return nullptr;
}

void CVol3tronDlg::SelectTab(int index)
{
	m_tabResults.SetCurSel(index);
	RefreshActiveTabView();
}

void CVol3tronDlg::RefreshActiveTabView()
{
	int sel = m_tabResults.GetCurSel();
	for (size_t i = 0; i < m_tabs.size(); ++i)
		m_tabs[i]->pList->ShowWindow(static_cast<int>(i) == sel ? SW_SHOW : SW_HIDE);

	if (sel >= 0 && sel < static_cast<int>(m_tabs.size()))
		SetDlgItemText(IDC_EDIT_FILTER, m_tabs[sel]->lastFilterText);
	else
		SetDlgItemText(IDC_EDIT_FILTER, _T(""));
}

void CVol3tronDlg::CloseTab(int index)
{
	if (index < 0 || index >= static_cast<int>(m_tabs.size()))
		return;

	ResultTab* tab = m_tabs[index].get();
	tab->pList->DestroyWindow();
	delete tab->pList;

	m_tabResults.DeleteItem(index);
	m_tabs.erase(m_tabs.begin() + index);

	UpdateWelcomePanelVisibility();
	RefreshActiveTabView();
}

void CVol3tronDlg::OnBnClickedBtnClosetab()
{
	CloseTab(m_tabResults.GetCurSel());
}

void CVol3tronDlg::OnTcnSelchangeTabResults(NMHDR* /*pNMHDR*/, LRESULT* pResult)
{
	RefreshActiveTabView();
	*pResult = 0;
}

void CVol3tronDlg::OnNMRclickTabResults(NMHDR* /*pNMHDR*/, LRESULT* pResult)
{
	CPoint screenPt;
	GetCursorPos(&screenPt);
	CPoint clientPt = screenPt;
	m_tabResults.ScreenToClient(&clientPt);

	TCHITTESTINFO hti = {};
	hti.pt = clientPt;
	int idx = m_tabResults.HitTest(&hti);
	if (idx >= 0)
	{
		m_contextTabIndex = idx;
		CMenu menu;
		menu.LoadMenu(IDR_TAB_CONTEXTMENU);
		CMenu* pPopup = menu.GetSubMenu(0);
		if (pPopup != nullptr)
			pPopup->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, screenPt.x, screenPt.y, this);
	}
	*pResult = 0;
}

void CVol3tronDlg::OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct)
{
	if (nIDCtl == IDC_TAB_RESULTS && lpDrawItemStruct->CtlType == ODT_TAB)
	{
		int index = static_cast<int>(lpDrawItemStruct->itemID);
		bool selected = (lpDrawItemStruct->itemState & ODS_SELECTED) != 0;

		CDC dc;
		dc.Attach(lpDrawItemStruct->hDC);
		CRect rc = lpDrawItemStruct->rcItem;

		static const COLORREF kSelectedBg = RGB(255, 255, 255);
		static const COLORREF kUnselectedBg = RGB(206, 206, 206);
		static const COLORREF kAccent = RGB(0, 120, 215);
		static const COLORREF kSelectedText = RGB(0, 0, 0);
		static const COLORREF kUnselectedText = RGB(80, 80, 80);

		dc.FillSolidRect(rc, selected ? kSelectedBg : kUnselectedBg);
		if (selected)
		{
			CRect accentRc(rc.left, rc.top, rc.right, rc.top + 3);
			dc.FillSolidRect(accentRc, kAccent);
		}

		TCHAR buf[256] = {};
		TCITEM item = {};
		item.mask = TCIF_TEXT;
		item.pszText = buf;
		item.cchTextMax = 256;
		m_tabResults.GetItem(index, &item);

		CFont* pOldFont = dc.SelectObject(selected ? &m_tabBoldFont : m_tabResults.GetFont());
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(selected ? kSelectedText : kUnselectedText);

		CRect textRc = rc;
		textRc.top += 3;
		dc.DrawText(buf, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

		dc.SelectObject(pOldFont);
		dc.Detach();
		return;
	}

	CDialogEx::OnDrawItem(nIDCtl, lpDrawItemStruct);
}

void CVol3tronDlg::OnTabClose()
{
	if (m_contextTabIndex >= 0)
		CloseTab(m_contextTabIndex);
	m_contextTabIndex = -1;
}

void CVol3tronDlg::OnNMDblclkListHistory(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pia = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);
	if (pia->iItem >= 0)
	{
		int runId = static_cast<int>(m_listHistory.GetItemData(pia->iItem));
		ResultTab* tab = FindTabByRunId(runId);
		if (tab != nullptr)
		{
			for (size_t i = 0; i < m_tabs.size(); ++i)
			{
				if (m_tabs[i].get() == tab)
				{
					SelectTab(static_cast<int>(i));
					break;
				}
			}
		}
		else
		{
			SetStatusText(_T("That run's tab has been closed."));
		}
	}
	*pResult = 0;
}

void CVol3tronDlg::OnEnChangeEditFilter()
{
	ResultTab* tab = GetActiveTab();
	if (tab == nullptr)
		return;

	CString filterText;
	GetDlgItemText(IDC_EDIT_FILTER, filterText);
	tab->lastFilterText = filterText;
	PopulateListFromRows(tab, filterText);
}

void CVol3tronDlg::PopulateListFromRows(ResultTab* tab, const CString& filterText)
{
	CListCtrl* pList = tab->pList;
	pList->SetRedraw(FALSE);
	pList->DeleteAllItems();

	CString filterLower = filterText;
	filterLower.MakeLower();

	int row = 0;
	for (const auto& csvRow : tab->rows)
	{
		bool match = filterLower.IsEmpty();
		if (!match)
		{
			for (const auto& field : csvRow)
			{
				CString f = field;
				f.MakeLower();
				if (f.Find(filterLower) >= 0)
				{
					match = true;
					break;
				}
			}
		}
		if (!match)
			continue;

		CString col0 = !csvRow.empty() ? csvRow[0] : CString();
		int idx = pList->InsertItem(row, col0);
		for (size_t c = 1; c < csvRow.size() && c < tab->headers.size(); ++c)
			pList->SetItemText(idx, static_cast<int>(c), csvRow[c]);
		++row;
	}

	pList->SetRedraw(TRUE);
	pList->Invalidate();
}

void CVol3tronDlg::OnLvnColumnclickAnyList(UINT /*id*/, NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLISTVIEW* pNMLV = reinterpret_cast<NMLISTVIEW*>(pNMHDR);

	ResultTab* tab = nullptr;
	for (auto& t : m_tabs)
	{
		if (t->pList->GetSafeHwnd() == pNMHDR->hwndFrom)
		{
			tab = t.get();
			break;
		}
	}

	if (tab != nullptr)
	{
		int col = pNMLV->iSubItem;
		if (tab->sortColumn == col)
			tab->sortAscending = !tab->sortAscending;
		else
		{
			tab->sortColumn = col;
			tab->sortAscending = true;
		}

		bool ascending = tab->sortAscending;
		std::sort(tab->rows.begin(), tab->rows.end(),
			[col, ascending](const CsvUtil::CsvRow& a, const CsvUtil::CsvRow& b)
			{
				CString av = static_cast<size_t>(col) < a.size() ? a[col] : CString();
				CString bv = static_cast<size_t>(col) < b.size() ? b[col] : CString();

				double an = 0.0, bn = 0.0;
				bool aIsNum = TryParseNumber(av, an);
				bool bIsNum = TryParseNumber(bv, bn);

				int cmp;
				if (aIsNum && bIsNum)
					cmp = (an < bn) ? -1 : (an > bn ? 1 : 0);
				else
					cmp = av.CompareNoCase(bv);

				return ascending ? (cmp < 0) : (cmp > 0);
			});

		CString filterText;
		GetDlgItemText(IDC_EDIT_FILTER, filterText);
		PopulateListFromRows(tab, filterText);
	}

	*pResult = 0;
}

void CVol3tronDlg::AppendHistoryEntry(int runId, const CString& imagePath, const CString& plugin,
	const CString& extraArgs, DWORD durationMs, const CString& status)
{
	CTime now = CTime::GetCurrentTime();
	CString timeStr = now.Format(_T("%H:%M:%S"));
	CString durationStr;
	durationStr.Format(_T("%.1f s"), durationMs / 1000.0);

	int idx = m_listHistory.InsertItem(0, timeStr);
	m_listHistory.SetItemText(idx, 1, GetFileNameOnly(imagePath));
	m_listHistory.SetItemText(idx, 2, plugin);
	m_listHistory.SetItemText(idx, 3, extraArgs);
	m_listHistory.SetItemText(idx, 4, durationStr);
	m_listHistory.SetItemText(idx, 5, status);
	m_listHistory.SetItemData(idx, static_cast<DWORD_PTR>(runId));
}

void CVol3tronDlg::OnViewClearhistory()
{
	m_listHistory.DeleteAllItems();
}

void CVol3tronDlg::OnBnClickedBtnSettings() { OnSettingsOpen(); }

void CVol3tronDlg::OnSettingsOpen()
{
	CSettingsDlg dlg(this);
	dlg.m_settings = m_appSettings;
	if (dlg.DoModal() == IDOK)
	{
		m_appSettings = dlg.m_settings;
		m_appSettings.Save();
	}
}

void CVol3tronDlg::OnToolsPlugins()
{
	CPluginManagerDlg dlg(this);
	dlg.m_pluginCatalogUrl = m_appSettings.pluginCatalogUrl;
	dlg.DoModal();
}

void CVol3tronDlg::OnToolsCheckenv()
{
	StartEnvironmentChecks(false);
}

void CVol3tronDlg::StartEnvironmentChecks(bool silent)
{
	m_envCheckSilent = silent;

	CString cmd;
	cmd.Format(_T("\"%s\" --version"), (LPCTSTR)m_appSettings.scriptPythonPath);
	CProcessRunner::Run(this, kPythonCheckRunId, cmd);
}

void CVol3tronDlg::StartVolatilityCheck()
{
	CString cmd;
	if (m_appSettings.useVolExecutable)
		cmd.Format(_T("\"%s\" -h"), (LPCTSTR)m_appSettings.volExePath);
	else
		cmd.Format(_T("\"%s\" \"%s\" -h"), (LPCTSTR)m_appSettings.scriptPythonPath, (LPCTSTR)m_appSettings.volScriptPath);

	CProcessRunner::Run(this, kVolatilityCheckRunId, cmd);
}

void CVol3tronDlg::StartPipInstallVolatility()
{
	if (!SystemInfoUtil::HasInternetConnection())
	{
		AfxMessageBox(_T("No internet connection detected, so \"pip install volatility3\" would just fail.\r\n\r\n")
			_T("Check your connection and try again."), MB_ICONWARNING);
		return;
	}

	SetStatusText(_T("Installing volatility3 via pip... this may take a minute."));
	CString cmd;
	cmd.Format(_T("\"%s\" -m pip install volatility3"), (LPCTSTR)m_appSettings.scriptPythonPath);
	CProcessRunner::Run(this, kPipInstallRunId, cmd);
}

void CVol3tronDlg::HandlePythonCheckResult(const CProcessRunner::Result& result)
{
	m_pythonFound = !result.launchFailed && result.exitCode == 0;

	if (!m_pythonFound)
	{
		CString msg;
		msg.Format(_T("Python was not found (tried \"%s\").\r\n\r\n")
			_T("Python 3 is required to run Volatility 3 from a python.exe + vol.py setup, and is also ")
			_T("what installs the \"vol\" launcher via pip.\r\n\r\nOpen the Python download page now?"),
			(LPCTSTR)m_appSettings.scriptPythonPath);
		if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING) == IDYES)
		{
			if (!SystemInfoUtil::HasInternetConnection())
			{
				AfxMessageBox(_T("No internet connection detected. Check your connection and try again."),
					MB_ICONWARNING);
			}
			else
			{
				ShellExecute(m_hWnd, _T("open"), _T("https://www.python.org/downloads/windows/"),
					NULL, NULL, SW_SHOWNORMAL);
			}
		}
	}

	// Launcher mode doesn't need Python directly, so it's always worth
	// checking; script mode can't possibly work without Python and a
	// configured vol.py path, so skip a check that would just fail for the
	// same reason we already told the user about.
	bool shouldCheckVolatility = m_appSettings.useVolExecutable
		? true
		: (m_pythonFound && !m_appSettings.volScriptPath.IsEmpty());

	if (shouldCheckVolatility)
	{
		StartVolatilityCheck();
		return;
	}

	if (!m_envCheckSilent)
	{
		if (!m_pythonFound)
			SetStatusText(_T("Skipped the Volatility 3 check since Python wasn't found."));
		else
			AfxMessageBox(_T("Set the vol.py path in Settings first, then check again."), MB_ICONINFORMATION);
	}
}

void CVol3tronDlg::HandleVolatilityCheckResult(const CProcessRunner::Result& result)
{
	bool found = !result.launchFailed && result.exitCode == 0;

	if (found)
	{
		// Launcher mode can find vol.exe fine even when the (separately
		// configured, and here already-reported-missing) scriptPythonPath
		// setting is wrong, so don't contradict the Python warning just shown.
		if (!m_envCheckSilent)
		{
			AfxMessageBox(m_pythonFound
				? _T("Python and Volatility 3 both look good.")
				: _T("Volatility 3 looks good. Python wasn't found at the configured path, ")
				  _T("but that's only needed if you use the python.exe + vol.py setup."),
				MB_ICONINFORMATION);
		}
		else
		{
			SetStatusText(m_pythonFound
				? _T("Ready. Python and Volatility 3 detected.")
				: _T("Ready. Volatility 3 detected."));
		}
		return;
	}

	if (m_appSettings.useVolExecutable)
	{
		if (m_pythonFound)
		{
			CString msg;
			msg.Format(_T("Volatility 3 was not found (tried \"%s\").\r\n\r\n")
				_T("Install it now via pip? This runs:\r\npip install volatility3"),
				(LPCTSTR)m_appSettings.volExePath);
			if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING) == IDYES)
				StartPipInstallVolatility();
		}
		else
		{
			SetStatusText(_T("Volatility 3 not found - install Python first, then use Tools > Check Environment."));
		}
	}
	else
	{
		CString msg;
		msg.Format(_T("Could not run vol.py at \"%s\".\r\n\r\n")
			_T("Check the path in Settings, or open the Volatility 3 GitHub page for setup instructions?"),
			(LPCTSTR)m_appSettings.volScriptPath);
		if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING) == IDYES)
		{
			if (!SystemInfoUtil::HasInternetConnection())
			{
				AfxMessageBox(_T("No internet connection detected. Check your connection and try again."),
					MB_ICONWARNING);
			}
			else
			{
				ShellExecute(m_hWnd, _T("open"), _T("https://github.com/volatilityfoundation/volatility3"),
					NULL, NULL, SW_SHOWNORMAL);
			}
		}
	}
}

void CVol3tronDlg::HandlePipInstallResult(const CProcessRunner::Result& result)
{
	if (!result.launchFailed && result.exitCode == 0)
	{
		SetStatusText(_T("volatility3 installed via pip."));
		AfxMessageBox(_T("volatility3 installed successfully.\r\n\r\nIf Vol3tron still can't find \"vol.exe\", ")
			_T("try restarting Vol3tron - pip may have just added it to your PATH."), MB_ICONINFORMATION);
	}
	else
	{
		SetStatusText(_T("Failed to install volatility3 via pip."));
		CString msg;
		msg.Format(_T("pip install volatility3 failed.\r\n\r\n%s"),
			result.stdErr.IsEmpty() ? _T("(no error output)") : (LPCTSTR)result.stdErr);
		AfxMessageBox(msg, MB_ICONERROR);
	}
}

LRESULT CVol3tronDlg::OnDownloadComplete(WPARAM wParam, LPARAM lParam)
{
	std::unique_ptr<CHttpDownloader::Result> result(reinterpret_cast<CHttpDownloader::Result*>(lParam));

	if (static_cast<int>(wParam) == kUpdateCheckRequestId)
		HandleUpdateCheckResult(*result);

	return 0;
}

void CVol3tronDlg::StartUpdateCheck(bool silent)
{
	if (!SystemInfoUtil::HasInternetConnection())
	{
		if (!silent)
		{
			AfxMessageBox(_T("No internet connection detected. Check your connection and try again."),
				MB_ICONWARNING);
		}
		return;
	}

	m_updateCheckSilent = silent;
	if (!silent)
		SetStatusText(_T("Checking for updates..."));
	CHttpDownloader::DownloadAsync(this, kUpdateCheckRequestId, kUpdateCheckApiUrl);
}

void CVol3tronDlg::HandleUpdateCheckResult(const CHttpDownloader::Result& result)
{
	if (!result.success)
	{
		// Expected for now: this repo is currently private, and GitHub's
		// release API 404s for a private repo without an auth token (which
		// this exe has no safe way to embed) - so silently swallow it during
		// the automatic startup check, same as any other transient network
		// hiccup, and only surface it when the user explicitly asked.
		if (!m_updateCheckSilent)
		{
			CString msg;
			msg.Format(_T("Could not check for updates.\r\n\r\n%s"),
				result.errorMessage.IsEmpty() ? _T("(no error details)") : (LPCTSTR)result.errorMessage);
			AfxMessageBox(msg, MB_ICONWARNING);
			SetStatusText(_T("Could not check for updates."));
		}
		return;
	}

	CStringA utf8(reinterpret_cast<const char*>(result.data.empty() ? (const BYTE*)"" : result.data.data()),
		static_cast<int>(result.data.size()));
	CString text(CA2T(utf8, CP_UTF8));

	Json::Value root;
	CString parseErr;
	if (!Json::Parse(text, root, parseErr) || !root.IsObject())
	{
		if (!m_updateCheckSilent)
		{
			AfxMessageBox(_T("Could not check for updates: the response wasn't valid JSON."), MB_ICONWARNING);
			SetStatusText(_T("Could not check for updates."));
		}
		return;
	}

	CString tag = root.Get(_T("tag_name")).AsString();
	CString releaseUrl = root.Get(_T("html_url")).AsString();

	if (tag.IsEmpty())
	{
		// A private repo's "latest release" request comes back as a JSON
		// object (e.g. {"message":"Not Found",...}), not an HTTP error, so
		// this is the actual placeholder path until the repo goes public.
		if (!m_updateCheckSilent)
		{
			AfxMessageBox(_T("Could not check for updates (no release information was returned).\r\n\r\n")
				_T("This may mean no release has been published yet."), MB_ICONWARNING);
			SetStatusText(_T("Could not check for updates."));
		}
		return;
	}

	if (IsNewerVersion(tag, _T(VER_FILEVERSION_STR)))
	{
		CString msg;
		msg.Format(_T("A newer version of Vol3tron is available: %s (you have %hs).\r\n\r\n")
			_T("Open the release page now?"), (LPCTSTR)tag, VER_FILEVERSION_STR);
		if (AfxMessageBox(msg, MB_YESNO | MB_ICONINFORMATION) == IDYES && !releaseUrl.IsEmpty())
			ShellExecute(m_hWnd, _T("open"), releaseUrl, NULL, NULL, SW_SHOWNORMAL);
	}
	else if (!m_updateCheckSilent)
	{
		AfxMessageBox(_T("You're running the latest version of Vol3tron."), MB_ICONINFORMATION);
		SetStatusText(_T("You're running the latest version."));
	}
}

void CVol3tronDlg::OnHelpCheckforupdates()
{
	StartUpdateCheck(false);
}

void CVol3tronDlg::OnHelpVisitgithub()
{
	if (!SystemInfoUtil::HasInternetConnection())
	{
		AfxMessageBox(_T("No internet connection detected. Check your connection and try again."), MB_ICONWARNING);
		return;
	}
	ShellExecute(m_hWnd, _T("open"), _T("https://github.com/alternat0r/vol3tron"), NULL, NULL, SW_SHOWNORMAL);
}

void CVol3tronDlg::OnAppAbout()
{
	CAboutDlg dlg;
	dlg.DoModal();
}

void CVol3tronDlg::OnAppExit()
{
	if (ConfirmExit())
		EndDialog(IDCANCEL);
}

void CVol3tronDlg::OnCancel()
{
	// The base implementation just does EndDialog(IDCANCEL) - this is the
	// one place MFC routes the ESC key, the title bar's Close button, and
	// the system menu's Close item all through, so gating it here covers
	// every accidental-exit path except File > Exit (handled separately,
	// same check). Not calling the base class at all keeps the dialog open
	// when the user backs out.
	if (ConfirmExit())
		CDialogEx::OnCancel();
}

bool CVol3tronDlg::ConfirmExit()
{
	if (m_activeRunId != 0)
	{
		CString msg;
		msg.Format(_T("A plugin is still running (%s).\r\n\r\n")
			_T("Exiting now will cancel it and you'll lose its results.\r\n\r\nExit anyway?"),
			(LPCTSTR)m_pendingPlugin);
		return AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING) == IDYES;
	}

	return AfxMessageBox(_T("Exit Vol3tron?"), MB_YESNO | MB_ICONQUESTION) == IDYES;
}

CString CVol3tronDlg::ExportFileFilter(ExportFormat format)
{
	switch (format)
	{
	case ExportFormat::Text: return _T("Text Files (*.txt)|*.txt|All Files (*.*)|*.*||");
	case ExportFormat::Pdf:  return _T("PDF Files (*.pdf)|*.pdf|All Files (*.*)|*.*||");
	case ExportFormat::Json: return _T("JSON Files (*.json)|*.json|All Files (*.*)|*.*||");
	default:                 return _T("CSV Files (*.csv)|*.csv|All Files (*.*)|*.*||");
	}
}

CString CVol3tronDlg::ExportFileExtension(ExportFormat format)
{
	switch (format)
	{
	case ExportFormat::Text: return _T("txt");
	case ExportFormat::Pdf:  return _T("pdf");
	case ExportFormat::Json: return _T("json");
	default:                 return _T("csv");
	}
}

void CVol3tronDlg::WriteTabularFile(const CString& path, const CString& title,
	const std::vector<CString>& headers, const std::vector<CsvUtil::CsvRow>& rows, ExportFormat format)
{
	switch (format)
	{
	case ExportFormat::Text:
		WriteTextToFile(path, title, headers, rows);
		break;
	case ExportFormat::Pdf:
		PdfUtil::WriteTableToFile(path, title, headers, rows);
		break;
	case ExportFormat::Json:
		WriteJsonToFile(path, title, headers, rows);
		break;
	default:
		WriteCsvToFile(path, headers, rows);
		break;
	}
}

void CVol3tronDlg::ExportTab(ResultTab* tab, ExportFormat format)
{
	if (tab == nullptr)
	{
		AfxMessageBox(_T("No result tab is selected."));
		return;
	}

	CString safePlugin = tab->plugin;
	safePlugin.Replace(_T('.'), _T('_'));

	CString suggested = safePlugin + _T(".") + ExportFileExtension(format);

	CFileDialog dlg(FALSE, ExportFileExtension(format), suggested, OFN_OVERWRITEPROMPT,
		ExportFileFilter(format), this);
	if (dlg.DoModal() != IDOK)
		return;

	try
	{
		WriteTabularFile(dlg.GetPathName(), tab->plugin, tab->headers, tab->rows, format);
		SetStatusText(_T("Exported to ") + dlg.GetPathName());
	}
	catch (CFileException* e)
	{
		e->Delete();
		AfxMessageBox(_T("Failed to write the export file."));
	}
}

void CVol3tronDlg::OnFileExportcsv()
{
	ExportTab(GetActiveTab(), ExportFormat::Csv);
}

void CVol3tronDlg::OnFileExporttext()
{
	ExportTab(GetActiveTab(), ExportFormat::Text);
}

void CVol3tronDlg::OnFileExportpdf()
{
	ExportTab(GetActiveTab(), ExportFormat::Pdf);
}

void CVol3tronDlg::OnFileExportjson()
{
	ExportTab(GetActiveTab(), ExportFormat::Json);
}

void CVol3tronDlg::ExportAllTabs(ExportFormat format)
{
	if (m_tabs.empty())
	{
		AfxMessageBox(_T("There are no result tabs to export."));
		return;
	}

	CFolderPickerDialog dlg(NULL, OFN_FILEMUSTEXIST, this);
	if (dlg.DoModal() != IDOK)
		return;

	CString folder = dlg.GetPathName();
	CString ext = ExportFileExtension(format);
	int count = 0;
	for (auto& tab : m_tabs)
	{
		CString safePlugin = tab->plugin;
		safePlugin.Replace(_T('.'), _T('_'));

		CString filePath;
		filePath.Format(_T("%s\\%s_run%d.%s"), (LPCTSTR)folder, (LPCTSTR)safePlugin, tab->runId, (LPCTSTR)ext);

		try
		{
			WriteTabularFile(filePath, tab->plugin, tab->headers, tab->rows, format);
			++count;
		}
		catch (CFileException* e)
		{
			e->Delete();
		}
	}

	CString msg;
	msg.Format(_T("Exported %d tab(s) to %s"), count, (LPCTSTR)folder);
	SetStatusText(msg);
}

void CVol3tronDlg::OnFileExportall()
{
	ExportAllTabs(ExportFormat::Csv);
}

void CVol3tronDlg::OnFileExportallText()
{
	ExportAllTabs(ExportFormat::Text);
}

void CVol3tronDlg::OnFileExportallPdf()
{
	ExportAllTabs(ExportFormat::Pdf);
}

void CVol3tronDlg::OnFileExportallJson()
{
	ExportAllTabs(ExportFormat::Json);
}
