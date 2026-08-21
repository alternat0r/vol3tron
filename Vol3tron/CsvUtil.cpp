#include "pch.h"
#include "CsvUtil.h"
#include <algorithm>

namespace CsvUtil
{
	void ParseDocument(const CString& text, std::vector<CsvRow>& outRows)
	{
		outRows.clear();

		CsvRow row;
		CString field;
		bool inQuotes = false;
		int len = text.GetLength();

		for (int i = 0; i < len; ++i)
		{
			TCHAR c = text[i];

			if (inQuotes)
			{
				if (c == _T('"'))
				{
					if (i + 1 < len && text[i + 1] == _T('"'))
					{
						field += _T('"');
						++i;
					}
					else
					{
						inQuotes = false;
					}
				}
				else
				{
					field += c;
				}
				continue;
			}

			if (c == _T('"') && field.IsEmpty())
			{
				inQuotes = true;
			}
			else if (c == _T(','))
			{
				row.push_back(field);
				field.Empty();
			}
			else if (c == _T('\r'))
			{
				if (i + 1 < len && text[i + 1] == _T('\n'))
				{
					// Wait for the following \n to terminate the row.
					continue;
				}
				row.push_back(field);
				field.Empty();
				outRows.push_back(row);
				row.clear();
			}
			else if (c == _T('\n'))
			{
				row.push_back(field);
				field.Empty();
				outRows.push_back(row);
				row.clear();
			}
			else
			{
				field += c;
			}
		}

		if (!field.IsEmpty() || !row.empty())
		{
			row.push_back(field);
			outRows.push_back(row);
		}
	}

	CString QuoteField(const CString& field)
	{
		if (field.Find(_T(',')) < 0 && field.Find(_T('"')) < 0 &&
			field.Find(_T('\n')) < 0 && field.Find(_T('\r')) < 0)
		{
			return field;
		}

		CString escaped = field;
		escaped.Replace(_T("\""), _T("\"\""));

		CString quoted;
		quoted.Format(_T("\"%s\""), (LPCTSTR)escaped);
		return quoted;
	}

	CString WriteDocument(const std::vector<CString>& headers, const std::vector<CsvRow>& rows)
	{
		CString out;

		for (size_t c = 0; c < headers.size(); ++c)
		{
			if (c > 0)
				out += _T(",");
			out += QuoteField(headers[c]);
		}
		out += _T("\r\n");

		for (const CsvRow& row : rows)
		{
			for (size_t c = 0; c < row.size(); ++c)
			{
				if (c > 0)
					out += _T(",");
				out += QuoteField(row[c]);
			}
			out += _T("\r\n");
		}

		return out;
	}

	std::vector<int> ComputeDisplayWidths(const std::vector<CString>& headers,
		const std::vector<CsvRow>& rows, int minWidth, int maxWidth)
	{
		std::vector<int> widths(headers.size(), minWidth);

		for (size_t c = 0; c < headers.size(); ++c)
			widths[c] = std::max(widths[c], headers[c].GetLength());

		for (const CsvRow& row : rows)
		{
			for (size_t c = 0; c < row.size() && c < widths.size(); ++c)
				widths[c] = std::max(widths[c], row[c].GetLength());
		}

		for (int& w : widths)
			w = std::min(w, maxWidth);

		return widths;
	}

	CString FormatPlainRow(const CsvRow& fields, const std::vector<int>& widths)
	{
		CString out;

		for (size_t c = 0; c < widths.size(); ++c)
		{
			CString field = (c < fields.size()) ? fields[c] : CString();
			int w = widths[c];

			if (field.GetLength() > w)
			{
				field = (w > 3) ? (field.Left(w - 3) + _T("...")) : field.Left(w);
			}

			if (c > 0)
				out += _T("  ");
			out += field;

			int pad = w - field.GetLength();
			if (pad > 0 && c + 1 < widths.size())
				out.Append(CString(_T(' '), pad));
		}

		return out;
	}
}
