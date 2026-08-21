#pragma once

#include <afxstr.h>

// Reads the true OS name/edition/build straight from the registry rather
// than via GetVersionEx (which lies about the OS version unless the exe's
// manifest lists compatibility GUIDs for every target OS - not worth adding
// just to display a string).
namespace SystemInfoUtil
{
	// e.g. "Windows 11 Pro, version 24H2 (build 26100.2033), x64"
	CString GetOSDisplayString();
}
