#pragma once

#include <vector>
#include <afxstr.h>
#include "CsvUtil.h"

// Hand-built, minimal multi-page PDF writer for tabular Volatility 3 results
// - no external PDF library, matching the rest of this project (hand-rolled
// JSON, no vendored dependencies). Renders headers/rows as a monospaced
// (Courier) table, repeating the header row on every page, so columns stay
// visually aligned the way they do in the plain-text export.
//
// Only Latin-1/WinAnsi characters are representable, since it relies on the
// standard, non-embedded Courier/Courier-Bold fonts every PDF reader already
// has; anything outside that range is replaced with '?'.
namespace PdfUtil
{
	void WriteTableToFile(const CString& path, const CString& title,
		const std::vector<CString>& headers, const std::vector<CsvUtil::CsvRow>& rows);
}
