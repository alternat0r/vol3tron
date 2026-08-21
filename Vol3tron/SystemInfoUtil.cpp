#include "pch.h"
#include "SystemInfoUtil.h"
#include <wininet.h>
#pragma comment(lib, "wininet.lib")

namespace
{
	CString ReadRegString(HKEY hKey, LPCTSTR valueName)
	{
		TCHAR buf[256] = {};
		DWORD size = sizeof(buf);
		DWORD type = 0;
		if (RegQueryValueEx(hKey, valueName, NULL, &type, reinterpret_cast<LPBYTE>(buf), &size) == ERROR_SUCCESS &&
			(type == REG_SZ || type == REG_EXPAND_SZ))
		{
			return CString(buf);
		}
		return CString();
	}

	DWORD ReadRegDword(HKEY hKey, LPCTSTR valueName, DWORD fallback)
	{
		DWORD value = 0;
		DWORD size = sizeof(value);
		DWORD type = 0;
		if (RegQueryValueEx(hKey, valueName, NULL, &type, reinterpret_cast<LPBYTE>(&value), &size) == ERROR_SUCCESS &&
			type == REG_DWORD)
		{
			return value;
		}
		return fallback;
	}

	CString GetArchString()
	{
		SYSTEM_INFO si = {};
		GetNativeSystemInfo(&si);
		switch (si.wProcessorArchitecture)
		{
		case PROCESSOR_ARCHITECTURE_AMD64: return _T("x64");
		case PROCESSOR_ARCHITECTURE_ARM64: return _T("ARM64");
		case PROCESSOR_ARCHITECTURE_INTEL: return _T("x86");
		default: return _T("unknown architecture");
		}
	}
}

CString SystemInfoUtil::GetOSDisplayString()
{
	HKEY hKey = NULL;
	if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, _T("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"), 0,
		KEY_READ, &hKey) != ERROR_SUCCESS)
	{
		return _T("Windows (version unknown)");
	}

	CString productName = ReadRegString(hKey, _T("ProductName"));
	CString displayVersion = ReadRegString(hKey, _T("DisplayVersion"));
	if (displayVersion.IsEmpty())
		displayVersion = ReadRegString(hKey, _T("ReleaseId"));
	CString buildNumber = ReadRegString(hKey, _T("CurrentBuildNumber"));
	DWORD ubr = ReadRegDword(hKey, _T("UBR"), 0);

	RegCloseKey(hKey);

	if (productName.IsEmpty())
		productName = _T("Windows");

	// ProductName still reads "Windows 10 ..." on some Windows 11 builds
	// (a long-standing, well-known registry quirk) - correct it using the
	// build number, which is the one field that's always accurate.
	long build = _tstol(buildNumber);
	if (build >= 22000 && productName.Find(_T("Windows 10")) == 0)
		productName = _T("Windows 11") + productName.Mid(10);

	CString result = productName;

	if (!displayVersion.IsEmpty())
	{
		CString piece;
		piece.Format(_T(", version %s"), (LPCTSTR)displayVersion);
		result += piece;
	}

	if (!buildNumber.IsEmpty())
	{
		CString piece;
		if (ubr > 0)
			piece.Format(_T(" (build %s.%lu)"), (LPCTSTR)buildNumber, ubr);
		else
			piece.Format(_T(" (build %s)"), (LPCTSTR)buildNumber);
		result += piece;
	}

	result += _T(", ") + GetArchString();

	return result;
}

bool SystemInfoUtil::IsLegacyUnsupportedOS()
{
	HKEY hKey = NULL;
	if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, _T("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"), 0,
		KEY_READ, &hKey) != ERROR_SUCCESS)
	{
		return true; // Couldn't even read this - not a config seen on any supported version.
	}

	CString buildNumber = ReadRegString(hKey, _T("CurrentBuildNumber"));
	RegCloseKey(hKey);

	long build = _tstol(buildNumber);
	return build < 9200; // Windows 8 RTM's build number; anything older is Windows 7 or earlier.
}

bool SystemInfoUtil::HasInternetConnection()
{
	DWORD flags = 0;
	return InternetGetConnectedState(&flags, 0) != FALSE;
}
