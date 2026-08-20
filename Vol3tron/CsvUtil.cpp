#include "pch.h"
#include "CsvUtil.h"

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
}
