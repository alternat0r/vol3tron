#pragma once

#include <vector>
#include "ProcessRunner.h"

class CVol3tronDlg;

// Run > Run All Plugins & Zip...: runs every plugin relevant to the current
// platform against the loaded image, one at a time (checking the result
// cache first, same as a normal Run), and offers to bundle every successful
// plugin's CSV output into a single ZIP file. Plugins that write files as a
// side effect (dumpfiles, procdump, moddump, ...) are filtered out by the
// caller before this dialog ever sees them - a batch run has no per-plugin
// place to pick an output folder or a PID, so those need to stay a
// deliberate, individual action.
class CBatchRunDlg : public CDialogEx
{
public:
	// pOwner supplies BuildCommandLine/GetImagePath/IsCacheEnabled so this
	// dialog builds the exact same command line a normal Run would, rather
	// than duplicating that logic.
	CBatchRunDlg(CVol3tronDlg* pOwner, const std::vector<CString>& plugins, CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_BATCH_RUN_DIALOG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual void OnCancel();

	afx_msg LRESULT OnRunComplete(WPARAM wParam, LPARAM lParam);
	afx_msg void OnBnClickedSaveZip();

	DECLARE_MESSAGE_MAP()

private:
	enum class Status { Pending, Running, Success, Failed, Cached };

	struct Entry
	{
		CString plugin;
		Status status = Status::Pending;
		CString csvText; // valid only when status is Success or Cached
		int rowCount = 0;
	};

	CVol3tronDlg* m_pOwner;
	std::vector<Entry> m_entries;
	int m_currentIndex = -1;
	int m_currentRunId = 0;
	bool m_cancelRequested = false;
	bool m_finished = false;

	CListCtrl m_list;
	CProgressCtrl m_progress;

	void StartNext();
	void FinishBatch();
	void UpdateRow(int index);
	void UpdateStatusText();
	static CString StatusText(Status s);
};
