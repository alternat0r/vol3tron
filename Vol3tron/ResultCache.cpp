#include "pch.h"
#include "ResultCache.h"
#include "PluginStore.h"

#include <atlconv.h>
#include <shellapi.h>
#include <vector>
#pragma comment(lib, "shell32.lib")

namespace
{
	// Mirrors PluginStore's own private ReadUtf8File/WriteUtf8File - not
	// reusable directly since those are file-local to PluginStore.cpp, but
	// the same small, proven shape (UTF-8 with a BOM, quietly non-fatal on
	// any I/O error since caching is a best-effort optimization, never a
	// correctness requirement).
	bool ReadUtf8File(const CString& path, CString& outContent)
	{
		CFile file;
		if (!file.Open(path, CFile::modeRead | CFile::typeBinary))
			return false;

		ULONGLONG len64 = file.GetLength();
		int len = static_cast<int>(len64);
		if (len <= 0)
		{
			outContent.Empty();
			return true;
		}

		std::vector<char> buf(static_cast<size_t>(len));
		file.Read(buf.data(), static_cast<UINT>(len));
		file.Close();

		int start = 0;
		if (len >= 3 && (BYTE)buf[0] == 0xEF && (BYTE)buf[1] == 0xBB && (BYTE)buf[2] == 0xBF)
			start = 3;

		CStringA utf8(buf.data() + start, len - start);
		outContent = CString(CA2T(utf8, CP_UTF8));
		return true;
	}

	bool WriteUtf8File(const CString& path, const CString& content)
	{
		try
		{
			CFile file(path, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary);
			static const BYTE bom[3] = { 0xEF, 0xBB, 0xBF };
			file.Write(bom, 3);
			CStringA utf8(CT2A(content, CP_UTF8));
			file.Write((LPCSTR)utf8, utf8.GetLength());
			file.Close();
			return true;
		}
		catch (CFileException* e)
		{
			e->Delete();
			return false;
		}
	}

	CString HashKey(const CString& key)
	{
		CStringA utf8(CT2A(key, CP_UTF8));
		std::vector<BYTE> bytes(utf8.GetLength());
		if (!bytes.empty())
			memcpy(bytes.data(), (LPCSTR)utf8, bytes.size());
		return PluginStore::Sha256Hex(bytes);
	}

	// One subfolder per distinct image path, so the on-disk layout also
	// doubles as "everything cached for this image" if that's ever useful
	// (e.g. a future per-image clear), rather than one flat pool of files.
	CString ImageCacheDir(const CString& imagePath)
	{
		CString dir = ResultCache::GetCacheRootDir() + _T("\\") + HashKey(imagePath);
		PluginStore::EnsureDirectoryExists(dir);
		return dir;
	}

	CString EntryPath(const CString& imagePath, const CString& plugin, const CString& extraArgs)
	{
		// \x1F (unit separator) as the join character just needs to be
		// something that won't plausibly appear in a plugin name or an
		// extra-args string, so ("A", "BC") and ("AB", "C") can't collide.
		CString key = plugin + _T("\x1F") + extraArgs;
		return ImageCacheDir(imagePath) + _T("\\") + HashKey(key) + _T(".csv");
	}
}

bool ResultCache::IsCacheable(const CString& plugin, const CString& extraArgs)
{
	CString p = plugin;
	p.MakeLower();
	CString a = extraArgs;
	a.MakeLower();
	return p.Find(_T("dump")) < 0 && a.Find(_T("--dump")) < 0;
}

bool ResultCache::TryLoad(const CString& imagePath, const CString& plugin, const CString& extraArgs,
	CString& outCsvText)
{
	if (!IsCacheable(plugin, extraArgs))
		return false;

	return ReadUtf8File(EntryPath(imagePath, plugin, extraArgs), outCsvText);
}

void ResultCache::Store(const CString& imagePath, const CString& plugin, const CString& extraArgs,
	const CString& csvText)
{
	if (!IsCacheable(plugin, extraArgs))
		return;

	WriteUtf8File(EntryPath(imagePath, plugin, extraArgs), csvText);
}

void ResultCache::ClearAll()
{
	CString root = GetCacheRootDir();

	// SHFILEOPSTRUCT::pFrom needs a buffer holding a list of paths, each
	// null-terminated, with one MORE null terminating the whole list.
	// CString's own implicit terminator only ever accounts for the first
	// one - appending an embedded '\0' as "content" doesn't reliably leave a
	// second real null right after it (whatever happens to follow in the
	// buffer is uninitialized), so build the buffer explicitly instead.
	std::vector<TCHAR> buf(static_cast<size_t>(root.GetLength()) + 2, _T('\0'));
	memcpy(buf.data(), (LPCTSTR)root, static_cast<size_t>(root.GetLength()) * sizeof(TCHAR));

	SHFILEOPSTRUCT op = {};
	op.wFunc = FO_DELETE;
	op.pFrom = buf.data();
	op.fFlags = FOF_NO_UI | FOF_NOCONFIRMATION;
	SHFileOperation(&op);

	PluginStore::EnsureDirectoryExists(root);
}

CString ResultCache::GetCacheRootDir()
{
	TCHAR buf[MAX_PATH] = {};
	DWORD len = GetEnvironmentVariable(_T("LOCALAPPDATA"), buf, MAX_PATH);
	CString root = (len > 0 && len < MAX_PATH) ? CString(buf) : CString(_T("."));
	CString dir = root + _T("\\Vol3tron\\Cache");
	PluginStore::EnsureDirectoryExists(dir);
	return dir;
}
