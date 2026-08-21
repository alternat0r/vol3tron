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

	// True on Windows 7 or earlier (build < 9200, Windows 8's RTM build - the
	// same CurrentBuildNumber registry value GetOSDisplayString reads, so no
	// manifest compatibility GUIDs are needed for this to be accurate
	// either). Vol3tron isn't tested against anything that old; Common
	// Controls/theming/edit-control behavior it relies on can differ enough
	// there to be worth an explicit heads-up rather than a confusing failure
	// later.
	bool IsLegacyUnsupportedOS();

	// A quick, synchronous best-effort check (InternetGetConnectedState) -
	// not a real reachability test (it can be wrong behind some proxies/VPNs
	// or on a LAN with no internet uplink), just enough to turn "pip failed
	// with a wall of network errors" into a clearer message before even
	// trying, for the couple of places Vol3tron reaches out to the internet
	// (opening the Python/Volatility download pages, pip install).
	bool HasInternetConnection();
}
