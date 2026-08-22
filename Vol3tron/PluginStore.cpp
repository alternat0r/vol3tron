#include "pch.h"
#include "PluginStore.h"
#include "JsonUtil.h"

#include <atlconv.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

namespace
{
	bool ReadUtf8File(const CString& path, CString& outContent)
	{
		CFile file;
		CFileException fe;
		if (!file.Open(path, CFile::modeRead | CFile::typeBinary, &fe))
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

	bool WriteUtf8File(const CString& path, const CString& content, CString& errorMsg)
	{
		try
		{
			CFile file(path, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary);
			CStringA utf8(CT2A(content, CP_UTF8));
			file.Write((LPCSTR)utf8, utf8.GetLength());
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

	Json::Value PluginToJson(const InstalledPlugin& p)
	{
		Json::Value v = Json::Value::MakeObject();
		v.Set(_T("id"), Json::Value::MakeString(p.id));
		v.Set(_T("title"), Json::Value::MakeString(p.title));
		v.Set(_T("plugin_name"), Json::Value::MakeString(p.pluginName));
		v.Set(_T("description"), Json::Value::MakeString(p.description));
		v.Set(_T("os"), Json::Value::MakeString(p.osTags));
		v.Set(_T("source"), Json::Value::MakeString(p.source));
		v.Set(_T("source_ref"), Json::Value::MakeString(p.sourceRef));
		v.Set(_T("installed_at"), Json::Value::MakeString(p.installedAt));
		v.Set(_T("enabled"), Json::Value::MakeBool(p.enabled));

		Json::Value files = Json::Value::MakeArray();
		for (const auto& f : p.files)
		{
			Json::Value fv = Json::Value::MakeObject();
			fv.Set(_T("path"), Json::Value::MakeString(f.path));
			fv.Set(_T("sha256"), Json::Value::MakeString(f.sha256));
			fv.Set(_T("size"), Json::Value::MakeNumber(static_cast<double>(f.size)));
			files.Append(fv);
		}
		v.Set(_T("files"), files);
		return v;
	}

	InstalledPlugin PluginFromJson(const Json::Value& v)
	{
		InstalledPlugin p;
		p.id = v.Get(_T("id")).AsString();
		p.title = v.Get(_T("title")).AsString();
		p.pluginName = v.Get(_T("plugin_name")).AsString();
		p.description = v.Get(_T("description")).AsString();
		p.osTags = v.Get(_T("os")).AsString();
		p.source = v.Get(_T("source")).AsString();
		p.sourceRef = v.Get(_T("source_ref")).AsString();
		p.installedAt = v.Get(_T("installed_at")).AsString();
		p.enabled = v.Get(_T("enabled")).AsBool();

		const Json::Value& files = v.Get(_T("files"));
		for (size_t i = 0; i < files.Size(); ++i)
		{
			const Json::Value& fv = files.At(i);
			PluginFile f;
			f.path = fv.Get(_T("path")).AsString();
			f.sha256 = fv.Get(_T("sha256")).AsString();
			f.size = static_cast<long long>(fv.Get(_T("size")).AsNumber());
			p.files.push_back(f);
		}
		return p;
	}
}

void PluginStore::EnsureDirectoryExists(const CString& path)
{
	if (path.IsEmpty())
		return;
	if (GetFileAttributes(path) != INVALID_FILE_ATTRIBUTES)
		return;

	int pos = path.ReverseFind(_T('\\'));
	if (pos > 0)
		EnsureDirectoryExists(path.Left(pos));

	CreateDirectory(path, NULL);
}

CString PluginStore::GetPluginsRootDir()
{
	TCHAR buf[MAX_PATH] = {};
	DWORD len = GetEnvironmentVariable(_T("LOCALAPPDATA"), buf, MAX_PATH);
	CString root = (len > 0 && len < MAX_PATH) ? CString(buf) : CString(_T("."));
	CString dir = root + _T("\\Vol3tron\\Plugins");
	EnsureDirectoryExists(dir);
	return dir;
}

CString PluginStore::GetPluginFolder(const CString& id)
{
	return GetPluginsRootDir() + _T("\\") + id;
}

CString PluginStore::GetManifestPath()
{
	return GetPluginsRootDir() + _T("\\installed.json");
}

CString PluginStore::GetCatalogCachePath()
{
	return GetPluginsRootDir() + _T("\\catalog_cache.json");
}

bool PluginStore::SaveCatalogCache(const CString& json, CString& errorMsg)
{
	EnsureDirectoryExists(GetPluginsRootDir());
	return WriteUtf8File(GetCatalogCachePath(), json, errorMsg);
}

bool PluginStore::LoadCatalogCache(CString& outJson)
{
	return ReadUtf8File(GetCatalogCachePath(), outJson) && !outJson.IsEmpty();
}

std::vector<InstalledPlugin> PluginStore::LoadManifest()
{
	std::vector<InstalledPlugin> result;

	CString content;
	if (!ReadUtf8File(GetManifestPath(), content) || content.IsEmpty())
		return result;

	Json::Value root;
	CString err;
	if (!Json::Parse(content, root, err))
		return result;

	const Json::Value& plugins = root.Get(_T("plugins"));
	for (size_t i = 0; i < plugins.Size(); ++i)
		result.push_back(PluginFromJson(plugins.At(i)));

	return result;
}

bool PluginStore::SaveManifest(const std::vector<InstalledPlugin>& plugins, CString& errorMsg)
{
	Json::Value root = Json::Value::MakeObject();
	root.Set(_T("schema_version"), Json::Value::MakeNumber(1));

	Json::Value arr = Json::Value::MakeArray();
	for (const auto& p : plugins)
		arr.Append(PluginToJson(p));
	root.Set(_T("plugins"), arr);

	EnsureDirectoryExists(GetPluginsRootDir());
	return WriteUtf8File(GetManifestPath(), Json::Stringify(root), errorMsg);
}

CString PluginStore::BuildEnabledPluginDirsArg(const std::vector<InstalledPlugin>& plugins)
{
	CString result;
	for (const auto& p : plugins)
	{
		if (!p.enabled)
			continue;
		if (!result.IsEmpty())
			result += _T(";");
		result += GetPluginFolder(p.id);
	}
	return result;
}

CString PluginStore::CurrentIsoTimestamp()
{
	SYSTEMTIME st;
	GetSystemTime(&st);
	CString s;
	s.Format(_T("%04d-%02d-%02dT%02d:%02d:%02dZ"), st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
	return s;
}

CString PluginStore::Sha256Hex(const std::vector<BYTE>& data)
{
	CString result;

	BCRYPT_ALG_HANDLE hAlg = NULL;
	if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, NULL, 0)))
		return result;

	DWORD hashObjLen = 0, cbData = 0, hashLen = 0;
	BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&hashObjLen, sizeof(hashObjLen), &cbData, 0);
	BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, (PUCHAR)&hashLen, sizeof(hashLen), &cbData, 0);

	std::vector<BYTE> hashObj(hashObjLen);
	BCRYPT_HASH_HANDLE hHash = NULL;
	if (!BCRYPT_SUCCESS(BCryptCreateHash(hAlg, &hHash, hashObj.data(), hashObjLen, NULL, 0, 0)))
	{
		BCryptCloseAlgorithmProvider(hAlg, 0);
		return result;
	}

	BCryptHashData(hHash, (PUCHAR)(data.empty() ? (const BYTE*)"" : data.data()),
		static_cast<ULONG>(data.size()), 0);

	std::vector<BYTE> hash(hashLen);
	BCryptFinishHash(hHash, hash.data(), hashLen, 0);

	BCryptDestroyHash(hHash);
	BCryptCloseAlgorithmProvider(hAlg, 0);

	for (BYTE b : hash)
	{
		CString byteStr;
		byteStr.Format(_T("%02x"), b);
		result += byteStr;
	}
	return result;
}
