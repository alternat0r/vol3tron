#include "pch.h"
#include "ZipUtil.h"

#include <atlconv.h>

namespace
{
	DWORD Crc32(const BYTE* data, size_t len)
	{
		DWORD crc = 0xFFFFFFFFu;
		for (size_t i = 0; i < len; ++i)
		{
			crc ^= data[i];
			for (int bit = 0; bit < 8; ++bit)
				crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : (crc >> 1);
		}
		return ~crc;
	}

	// DOS date/time as ZIP's local/central headers require: date has
	// year-since-1980 in bits 15-9, month in 8-5, day in 4-0; time has hour
	// in 15-11, minute in 10-5, seconds/2 in 4-0.
	void DosDateTimeNow(WORD& dosDate, WORD& dosTime)
	{
		SYSTEMTIME st = {};
		GetLocalTime(&st);
		dosDate = static_cast<WORD>(((st.wYear - 1980) << 9) | (st.wMonth << 5) | st.wDay);
		dosTime = static_cast<WORD>((st.wHour << 11) | (st.wMinute << 5) | (st.wSecond / 2));
	}

	void AppendU16(std::vector<BYTE>& buf, WORD v)
	{
		buf.push_back(static_cast<BYTE>(v & 0xFF));
		buf.push_back(static_cast<BYTE>((v >> 8) & 0xFF));
	}

	void AppendU32(std::vector<BYTE>& buf, DWORD v)
	{
		buf.push_back(static_cast<BYTE>(v & 0xFF));
		buf.push_back(static_cast<BYTE>((v >> 8) & 0xFF));
		buf.push_back(static_cast<BYTE>((v >> 16) & 0xFF));
		buf.push_back(static_cast<BYTE>((v >> 24) & 0xFF));
	}

	void AppendBytes(std::vector<BYTE>& buf, const BYTE* data, size_t len)
	{
		buf.insert(buf.end(), data, data + len);
	}
}

bool ZipUtil::WriteZip(const CString& path, const std::vector<Entry>& entries, CString& errorMsg)
{
	std::vector<BYTE> out;

	WORD dosDate = 0, dosTime = 0;
	DosDateTimeNow(dosDate, dosTime);

	struct CentralRecord
	{
		CStringA nameUtf8;
		DWORD crc = 0;
		DWORD size = 0;
		DWORD localHeaderOffset = 0;
	};
	std::vector<CentralRecord> central;
	central.reserve(entries.size());

	// General-purpose bit 11 (0x0800, "language encoding flag / EFS") marks
	// the filename as UTF-8, so tools that respect it don't mis-decode any
	// non-ASCII plugin name.
	const WORD kGpFlags = 0x0800;

	for (const auto& entry : entries)
	{
		CStringA nameUtf8(CT2A(entry.name, CP_UTF8));
		DWORD crc = entry.data.empty() ? 0 : Crc32(entry.data.data(), entry.data.size());
		DWORD size = static_cast<DWORD>(entry.data.size());

		CentralRecord rec;
		rec.nameUtf8 = nameUtf8;
		rec.crc = crc;
		rec.size = size;
		rec.localHeaderOffset = static_cast<DWORD>(out.size());
		central.push_back(rec);

		// Local file header (PK\x03\x04)
		AppendU32(out, 0x04034b50);
		AppendU16(out, 20);          // version needed to extract
		AppendU16(out, kGpFlags);
		AppendU16(out, 0);           // compression method: 0 = store
		AppendU16(out, dosTime);
		AppendU16(out, dosDate);
		AppendU32(out, crc);
		AppendU32(out, size);        // compressed size == uncompressed size (store)
		AppendU32(out, size);
		AppendU16(out, static_cast<WORD>(nameUtf8.GetLength()));
		AppendU16(out, 0);           // extra field length
		AppendBytes(out, reinterpret_cast<const BYTE*>((LPCSTR)nameUtf8), nameUtf8.GetLength());
		if (size > 0)
			AppendBytes(out, entry.data.data(), entry.data.size());
	}

	DWORD centralDirOffset = static_cast<DWORD>(out.size());

	for (const auto& rec : central)
	{
		// Central directory file header (PK\x01\x02)
		AppendU32(out, 0x02014b50);
		AppendU16(out, 20);          // version made by
		AppendU16(out, 20);          // version needed to extract
		AppendU16(out, kGpFlags);
		AppendU16(out, 0);           // compression method
		AppendU16(out, dosTime);
		AppendU16(out, dosDate);
		AppendU32(out, rec.crc);
		AppendU32(out, rec.size);
		AppendU32(out, rec.size);
		AppendU16(out, static_cast<WORD>(rec.nameUtf8.GetLength()));
		AppendU16(out, 0);           // extra field length
		AppendU16(out, 0);           // file comment length
		AppendU16(out, 0);           // disk number start
		AppendU16(out, 0);           // internal file attributes
		AppendU32(out, 0x20);        // external file attributes: FILE_ATTRIBUTE_ARCHIVE
		AppendU32(out, rec.localHeaderOffset);
		AppendBytes(out, reinterpret_cast<const BYTE*>((LPCSTR)rec.nameUtf8), rec.nameUtf8.GetLength());
	}

	DWORD centralDirSize = static_cast<DWORD>(out.size()) - centralDirOffset;

	// End of central directory record (PK\x05\x06)
	AppendU32(out, 0x06054b50);
	AppendU16(out, 0);               // number of this disk
	AppendU16(out, 0);               // disk where central directory starts
	AppendU16(out, static_cast<WORD>(central.size()));
	AppendU16(out, static_cast<WORD>(central.size()));
	AppendU32(out, centralDirSize);
	AppendU32(out, centralDirOffset);
	AppendU16(out, 0);                // comment length

	try
	{
		CFile file(path, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary);
		if (!out.empty())
			file.Write(out.data(), static_cast<UINT>(out.size()));
		file.Close();
		return true;
	}
	catch (CFileException* e)
	{
		TCHAR msg[256] = {};
		e->GetErrorMessage(msg, 256);
		errorMsg = msg;
		e->Delete();
		return false;
	}
}
