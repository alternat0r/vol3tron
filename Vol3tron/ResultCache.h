#pragma once

#include <afxstr.h>

// Persists Volatility's raw "-r csv" output to disk, keyed by (image path,
// plugin, extra args), so re-running the exact same command against the
// exact same image can be skipped entirely - Volatility's own memory-image
// parsing is almost always what makes a run slow, not Vol3tron, and a large
// image can take minutes to scan for something the user already extracted
// once.
namespace ResultCache
{
	// False for anything that writes files as a side effect (dumpfiles,
	// procdump, moddump, or a "--dump" flag like the PID-dump context menu
	// action appends) - a cache hit would silently skip that side effect
	// (the file never gets written), so those are never stored or served.
	bool IsCacheable(const CString& plugin, const CString& extraArgs);

	// Looks up a previously stored result for this exact (image, plugin,
	// args) combination. Returns false (outCsvText untouched) on a miss, an
	// unreadable entry, or if IsCacheable would say no.
	bool TryLoad(const CString& imagePath, const CString& plugin, const CString& extraArgs, CString& outCsvText);

	// Stores csvText (Volatility's raw "-r csv" stdout) for this (image,
	// plugin, args) combination. No-op if IsCacheable says no.
	void Store(const CString& imagePath, const CString& plugin, const CString& extraArgs, const CString& csvText);

	// Deletes every cached result (Tools > Clear Result Cache).
	void ClearAll();

	// %LOCALAPPDATA%\Vol3tron\Cache - created on first access if missing.
	CString GetCacheRootDir();
}
