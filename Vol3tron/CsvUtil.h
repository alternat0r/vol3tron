#pragma once

#include <vector>
#include <afxstr.h>

// Minimal RFC-4180-ish CSV parsing/writing used to exchange tabular data
// with Volatility 3's "-r csv" renderer, and to export results back out.
namespace CsvUtil
{
	typedef std::vector<CString> CsvRow;

	// Parses the full text of a CSV document (as produced by Python's csv
	// module) into rows of fields. Handles quoted fields, embedded commas,
	// embedded newlines and doubled-quote escaping.
	void ParseDocument(const CString& text, std::vector<CsvRow>& outRows);

	// Serializes rows back to CSV text, quoting fields that need it.
	CString WriteDocument(const std::vector<CString>& headers, const std::vector<CsvRow>& rows);

	// Quotes a single field if it contains a comma, quote or newline.
	CString QuoteField(const CString& field);
}
