#pragma once

#include <vector>
#include <afxstr.h>

// A minimal, hand-rolled ZIP writer - "store" (uncompressed) entries only,
// no external library, matching PdfUtil's approach of writing a well-known
// file format directly rather than vendoring a dependency into a small,
// statically-linked exe. Uncompressed makes the entries larger than a real
// DEFLATE-based zip would, but the output is a fully standard, valid ZIP
// file that Explorer/7-Zip/unzip all open without complaint.
namespace ZipUtil
{
	struct Entry
	{
		CString name;         // entry filename inside the archive (no path separators)
		std::vector<BYTE> data;
	};

	// Writes path as a ZIP file containing entries, in order. Returns false
	// and fills errorMsg on failure (e.g. can't create the output file).
	bool WriteZip(const CString& path, const std::vector<Entry>& entries, CString& errorMsg);
}
