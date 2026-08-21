#include "pch.h"
#include "PdfUtil.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
	// Page geometry: US Letter, 36pt margins, 8pt Courier body / 11pt
	// Courier-Bold title, 10pt leading. All fixed - this is a plain
	// monospace table renderer, not a general layout engine.
	const double kPageWidth = 612.0;
	const double kPageHeight = 792.0;
	const double kMargin = 36.0;
	const double kLineHeight = 10.0;
	const int kHeaderOverheadLines = 4; // title, blank, header row, separator

	// Converts a CString to a PDF literal-string byte payload: characters
	// outside Latin-1 (which WinAnsiEncoding covers for the printable range)
	// become '?', and '(', ')', '\' are backslash-escaped as PDF requires.
	std::string ToPdfLiteral(const CString& text)
	{
		std::string out;
		out.reserve(static_cast<size_t>(text.GetLength()) + 8);

		int len = text.GetLength();
		for (int i = 0; i < len; ++i)
		{
			wchar_t wc = text[i];
			char c = (wc >= 0x20 && wc <= 0xFF) ? static_cast<char>(wc) : '?';

			if (c == '(' || c == ')' || c == '\\')
				out.push_back('\\');
			out.push_back(c);
		}

		return out;
	}

	void AppendObject(std::string& doc, std::vector<size_t>& offsets, int objNum, const std::string& body)
	{
		if (static_cast<size_t>(objNum) >= offsets.size())
			offsets.resize(objNum + 1, 0);
		offsets[objNum] = doc.size();

		doc += std::to_string(objNum);
		doc += " 0 obj\n";
		doc += body;
		doc += "\nendobj\n";
	}

	std::string BuildPageContentStream(const CString& title, int pageIndex, int pageCount,
		const std::vector<CString>& headers, const std::vector<int>& widths,
		const std::vector<CsvUtil::CsvRow>& pageRows)
	{
		CString titleLine;
		titleLine.Format(_T("%s (Page %d of %d)"), (LPCTSTR)title, pageIndex + 1, pageCount);

		double y = kPageHeight - kMargin;

		std::string s;
		s += "BT\n";
		s += "/F2 11 Tf\n";
		char buf[128];
		snprintf(buf, sizeof(buf), "%.2f %.2f Td\n", kMargin, y);
		s += buf;
		s += "(" + ToPdfLiteral(titleLine) + ") Tj\n";

		// Everything after the first line is a relative move (0 -leading Td),
		// so drop back to the body font once for the header/separator/rows.
		snprintf(buf, sizeof(buf), "0 %.2f Td\n", -kLineHeight * 2);
		s += buf;
		s += "/F2 8 Tf\n";
		s += "(" + ToPdfLiteral(CsvUtil::FormatPlainRow(headers, widths)) + ") Tj\n";

		CsvUtil::CsvRow dashes;
		for (int w : widths)
			dashes.push_back(CString(_T('-'), w));
		snprintf(buf, sizeof(buf), "0 %.2f Td\n", -kLineHeight);
		s += buf;
		s += "/F1 8 Tf\n";
		s += "(" + ToPdfLiteral(CsvUtil::FormatPlainRow(dashes, widths)) + ") Tj\n";

		for (const auto& row : pageRows)
		{
			snprintf(buf, sizeof(buf), "0 %.2f Td\n", -kLineHeight);
			s += buf;
			s += "(" + ToPdfLiteral(CsvUtil::FormatPlainRow(row, widths)) + ") Tj\n";
		}

		s += "ET\n";
		return s;
	}
}

void PdfUtil::WriteTableToFile(const CString& path, const CString& title,
	const std::vector<CString>& headers, const std::vector<CsvUtil::CsvRow>& rows)
{
	std::vector<int> widths = CsvUtil::ComputeDisplayWidths(headers, rows);

	double usableHeight = kPageHeight - 2 * kMargin;
	int linesPerPage = static_cast<int>(usableHeight / kLineHeight);
	int dataLinesPerPage = (std::max)(1, linesPerPage - kHeaderOverheadLines);

	int pageCount = rows.empty() ? 1 :
		static_cast<int>((rows.size() + dataLinesPerPage - 1) / dataLinesPerPage);

	std::string doc = "%PDF-1.4\n";
	std::vector<size_t> offsets;

	// Object 1: catalog: 2: pages tree; 3/4: standard, non-embedded fonts.
	AppendObject(doc, offsets, 1, "<< /Type /Catalog /Pages 2 0 R >>");
	AppendObject(doc, offsets, 3, "<< /Type /Font /Subtype /Type1 /BaseFont /Courier >>");
	AppendObject(doc, offsets, 4, "<< /Type /Font /Subtype /Type1 /BaseFont /Courier-Bold >>");

	// Pages start at object 5, alternating page/content-stream object pairs.
	std::string kids;
	for (int p = 0; p < pageCount; ++p)
	{
		int pageObj = 5 + 2 * p;
		int contentObj = pageObj + 1;

		size_t start = static_cast<size_t>(p) * dataLinesPerPage;
		size_t end = (std::min)(start + static_cast<size_t>(dataLinesPerPage), rows.size());
		std::vector<CsvUtil::CsvRow> pageRows(rows.begin() + start, rows.begin() + end);

		std::string content = BuildPageContentStream(title, p, pageCount, headers, widths, pageRows);

		std::string pageBody = "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " +
			std::to_string(static_cast<int>(kPageWidth)) + " " + std::to_string(static_cast<int>(kPageHeight)) +
			"] /Resources << /Font << /F1 3 0 R /F2 4 0 R >> >> /Contents " +
			std::to_string(contentObj) + " 0 R >>";
		AppendObject(doc, offsets, pageObj, pageBody);

		std::string contentBody = "<< /Length " + std::to_string(content.size()) + " >>\nstream\n" +
			content + "endstream";
		AppendObject(doc, offsets, contentObj, contentBody);

		kids += std::to_string(pageObj) + " 0 R ";
	}

	std::string pagesBody = "<< /Type /Pages /Kids [" + kids + "] /Count " + std::to_string(pageCount) + " >>";
	AppendObject(doc, offsets, 2, pagesBody);

	size_t xrefOffset = doc.size();
	int objCount = static_cast<int>(offsets.size());

	doc += "xref\n0 " + std::to_string(objCount) + "\n";
	doc += "0000000000 65535 f \n";
	for (int i = 1; i < objCount; ++i)
	{
		char entry[32];
		snprintf(entry, sizeof(entry), "%010zu 00000 n \n", offsets[i]);
		doc += entry;
	}

	doc += "trailer\n<< /Size " + std::to_string(objCount) + " /Root 1 0 R >>\n";
	doc += "startxref\n" + std::to_string(xrefOffset) + "\n%%EOF";

	// CFile::Open throws a CFileException on failure when no CFileException*
	// output parameter is supplied, matching WriteCsvToFile's convention.
	CFile file(path, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary);
	file.Write(doc.data(), static_cast<UINT>(doc.size()));
	file.Close();
}
