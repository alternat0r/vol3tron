#include "pch.h"
#include "Vol3tron.h"
#include "BatchRunDlg.h"
#include "Vol3tronDlg.h"
#include "CsvUtil.h"
#include "ResultCache.h"
#include "ZipUtil.h"

#include <atlconv.h>
#include <memory>

namespace
{
	// Far away from both the main dialog's ever-incrementing run ids and the
	// small negative ids reserved for environment checks - CProcessRunner
	// tracks in-flight runs by a single global runId map, so this only needs
	// to not collide with whatever else might be running, not be "small".
	const int kBatchRunIdBase = 500000;
}

CBatchRunDlg::CBatchRunDlg(CVol3tronDlg* pOwner, const std::vector<CString>& plugins, CWnd* pParent)
	: CDialogEx(IDD_BATCH_RUN_DIALOG, pParent), m_pOwner(pOwner)
{
	for (const auto& p : plugins)
	{
		Entry e;
		e.plugin = p;
		m_entries.push_back(e);
	}
}

void CBatchRunDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST_BATCH, m_list);
	DDX_Control(pDX, IDC_PROGRESS_BATCH, m_progress);
}

BEGIN_MESSAGE_MAP(CBatchRunDlg, CDialogEx)
	ON_BN_CLICKED(IDC_BTN_BATCH_SAVEZIP, &CBatchRunDlg::OnBnClickedSaveZip)
	ON_MESSAGE(CProcessRunner::WM_RUN_COMPLETE, &CBatchRunDlg::OnRunComplete)
END_MESSAGE_MAP()

BOOL CBatchRunDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
	m_list.InsertColumn(0, _T("Plugin"), LVCFMT_LEFT, 260);
	m_list.InsertColumn(1, _T("Status"), LVCFMT_LEFT, 80);
	m_list.InsertColumn(2, _T("Rows"), LVCFMT_RIGHT, 50);

	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		m_list.InsertItem(static_cast<int>(i), m_entries[i].plugin);
		UpdateRow(static_cast<int>(i));
	}

	m_progress.SetRange32(0, static_cast<int>(m_entries.size()));
	m_progress.SetPos(0);

	GetDlgItem(IDC_BTN_BATCH_SAVEZIP)->EnableWindow(FALSE);

	StartNext();

	return TRUE;
}

void CBatchRunDlg::StartNext()
{
	for (;;)
	{
		++m_currentIndex;
		if (m_cancelRequested || m_currentIndex >= static_cast<int>(m_entries.size()))
		{
			FinishBatch();
			return;
		}

		Entry& e = m_entries[m_currentIndex];

		CString cachedCsv;
		if (m_pOwner->IsCacheEnabled() &&
			ResultCache::TryLoad(m_pOwner->GetImagePath(), e.plugin, CString(), cachedCsv))
		{
			e.status = Status::Cached;
			e.csvText = cachedCsv;
			std::vector<CsvUtil::CsvRow> rows;
			CsvUtil::ParseDocument(cachedCsv, rows);
			e.rowCount = rows.empty() ? 0 : static_cast<int>(rows.size()) - 1;

			UpdateRow(m_currentIndex);
			m_progress.SetPos(m_currentIndex + 1);
			UpdateStatusText();
			GetDlgItem(IDC_BTN_BATCH_SAVEZIP)->EnableWindow(TRUE);
			continue; // No process was launched - move on immediately.
		}

		e.status = Status::Running;
		UpdateRow(m_currentIndex);
		UpdateStatusText();

		m_currentRunId = kBatchRunIdBase + m_currentIndex;
		CString cmd = m_pOwner->BuildCommandLine(m_currentRunId, e.plugin, CString());
		CProcessRunner::Run(this, m_currentRunId, cmd);
		return; // Wait for OnRunComplete.
	}
}

LRESULT CBatchRunDlg::OnRunComplete(WPARAM wParam, LPARAM lParam)
{
	std::unique_ptr<CProcessRunner::Result> result(reinterpret_cast<CProcessRunner::Result*>(lParam));
	int runId = static_cast<int>(wParam);

	if (runId != m_currentRunId || m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_entries.size()))
		return 0; // Stale message from a run we're no longer tracking.

	Entry& e = m_entries[m_currentIndex];
	if (!result->launchFailed && !result->cancelled && result->exitCode == 0)
	{
		e.status = Status::Success;
		e.csvText = result->stdOut;

		std::vector<CsvUtil::CsvRow> rows;
		CsvUtil::ParseDocument(result->stdOut, rows);
		e.rowCount = rows.empty() ? 0 : static_cast<int>(rows.size()) - 1;

		if (m_pOwner->IsCacheEnabled())
			ResultCache::Store(m_pOwner->GetImagePath(), e.plugin, CString(), result->stdOut);

		GetDlgItem(IDC_BTN_BATCH_SAVEZIP)->EnableWindow(TRUE);
	}
	else
	{
		e.status = Status::Failed;
	}

	UpdateRow(m_currentIndex);
	m_progress.SetPos(m_currentIndex + 1);
	UpdateStatusText();

	StartNext();
	return 0;
}

void CBatchRunDlg::FinishBatch()
{
	m_finished = true;

	int ok = 0, cached = 0, failed = 0;
	for (const auto& e : m_entries)
	{
		if (e.status == Status::Success) ++ok;
		else if (e.status == Status::Cached) ++cached;
		else if (e.status == Status::Failed) ++failed;
	}

	CString msg;
	if (m_cancelRequested)
		msg.Format(_T("Cancelled. %d succeeded, %d from cache, %d failed before stopping."), ok, cached, failed);
	else
		msg.Format(_T("Done. %d succeeded, %d from cache, %d failed."), ok, cached, failed);
	SetDlgItemText(IDC_STATIC_BATCH_STATUS, msg);

	GetDlgItem(IDC_BTN_BATCH_SAVEZIP)->EnableWindow(ok + cached > 0);
	SetDlgItemText(IDCANCEL, _T("Close"));
}

void CBatchRunDlg::UpdateRow(int index)
{
	const Entry& e = m_entries[index];
	m_list.SetItemText(index, 1, StatusText(e.status));

	CString rowsText;
	if (e.status == Status::Success || e.status == Status::Cached)
		rowsText.Format(_T("%d"), e.rowCount);
	m_list.SetItemText(index, 2, rowsText);
}

void CBatchRunDlg::UpdateStatusText()
{
	if (m_finished || m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_entries.size()))
		return;

	CString msg;
	msg.Format(_T("Running %d of %d: %s"), m_currentIndex + 1, static_cast<int>(m_entries.size()),
		(LPCTSTR)m_entries[m_currentIndex].plugin);
	SetDlgItemText(IDC_STATIC_BATCH_STATUS, msg);
}

CString CBatchRunDlg::StatusText(Status s)
{
	switch (s)
	{
	case Status::Running: return _T("Running...");
	case Status::Success:  return _T("OK");
	case Status::Cached:   return _T("Cached");
	case Status::Failed:   return _T("Failed");
	default:               return _T("Pending");
	}
}

void CBatchRunDlg::OnCancel()
{
	if (m_finished)
	{
		CDialogEx::OnCancel();
		return;
	}

	if (m_cancelRequested)
		return; // Already stopping - wait for the in-flight run to actually finish.

	if (AfxMessageBox(_T("A batch run is in progress. Cancel it?"), MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	m_cancelRequested = true;
	SetDlgItemText(IDC_STATIC_BATCH_STATUS, _T("Cancelling..."));
	if (m_currentRunId != 0)
		CProcessRunner::Cancel(m_currentRunId);

	// Don't close yet: the in-flight run's WM_RUN_COMPLETE still needs to
	// arrive naturally (OnRunComplete -> StartNext sees m_cancelRequested and
	// calls FinishBatch) - closing the window right now would leave that
	// message posted to an already-destroyed HWND, silently leaking its
	// heap-allocated Result.
}

void CBatchRunDlg::OnBnClickedSaveZip()
{
	std::vector<ZipUtil::Entry> zipEntries;
	for (const auto& e : m_entries)
	{
		if (e.status != Status::Success && e.status != Status::Cached)
			continue;

		ZipUtil::Entry ze;
		ze.name = e.plugin + _T(".csv");
		CStringA utf8(CT2A(e.csvText, CP_UTF8));
		const BYTE* bytes = reinterpret_cast<const BYTE*>((LPCSTR)utf8);
		ze.data.assign(bytes, bytes + utf8.GetLength());
		zipEntries.push_back(ze);
	}

	if (zipEntries.empty())
	{
		AfxMessageBox(_T("Nothing to save yet - no plugin has produced results."));
		return;
	}

	CString imageName = m_pOwner->GetImagePath();
	int slashPos = imageName.ReverseFind(_T('\\'));
	if (slashPos >= 0)
		imageName = imageName.Mid(slashPos + 1);
	int dotPos = imageName.ReverseFind(_T('.'));
	if (dotPos > 0)
		imageName = imageName.Left(dotPos);
	imageName.Replace(_T(' '), _T('_'));

	CString suggested;
	suggested.Format(_T("%s_triage.zip"), (LPCTSTR)imageName);

	CFileDialog dlg(FALSE, _T("zip"), suggested, OFN_OVERWRITEPROMPT,
		_T("ZIP Files (*.zip)|*.zip|All Files (*.*)|*.*||"), this);
	if (dlg.DoModal() != IDOK)
		return;

	CString errorMsg;
	if (ZipUtil::WriteZip(dlg.GetPathName(), zipEntries, errorMsg))
		AfxMessageBox(_T("Saved: ") + dlg.GetPathName(), MB_ICONINFORMATION);
	else
		AfxMessageBox(_T("Failed to write ZIP file: ") + errorMsg, MB_ICONERROR);
}
