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

	// Per-column display width (in characters) for a monospace plain-text or
	// PDF rendering: the max of the header/cell lengths in that column,
	// clamped to [minWidth, maxWidth] so one long field doesn't blow out the
	// whole table.
	std::vector<int> ComputeDisplayWidths(const std::vector<CString>& headers,
		const std::vector<CsvRow>& rows, int minWidth = 4, int maxWidth = 40);

	// Pads/truncates each field to its column's display width and joins them
	// with two spaces, for plain-text and PDF export. A field longer than its
	// column width is truncated with a trailing ellipsis.
	CString FormatPlainRow(const CsvRow& fields, const std::vector<int>& widths);
}
