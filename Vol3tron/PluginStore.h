#pragma once

#include <vector>
#include <afxstr.h>

struct PluginFile
{
	CString path;   // relative to the plugin's own install folder
	CString sha256; // lower-case hex; expected hash from a catalog, or the
	                 // hash actually computed at install time for local imports
	long long size = 0;
};

struct InstalledPlugin
{
	CString id;          // stable id; doubles as the folder name under the plugins root
	CString title;
	CString pluginName;  // the Volatility 3 CLI plugin name, e.g. "prefetch.Prefetch"
	CString description;
	CString osTags;      // comma-joined, e.g. "windows,linux"
	CString source;      // "local" | "catalog" | "url"
	CString sourceRef;   // repo URL / source URL, for display
	CString installedAt; // ISO-8601 UTC timestamp
	bool enabled = false;
	std::vector<PluginFile> files;
};

// Manages Vol3tron's local store of third-party plugins: where they live on
// disk, the JSON manifest tracking their enabled state and provenance, and
// turning "enabled plugins" into the -p argument Volatility 3 expects.
namespace PluginStore
{
	// %LOCALAPPDATA%\Vol3tron\Plugins - created on first access if missing.
	CString GetPluginsRootDir();
	CString GetPluginFolder(const CString& id);
	CString GetManifestPath();

	// Local copy of the last successfully fetched plugin catalog, used as a
	// fallback when a later fetch over the network fails.
	CString GetCatalogCachePath();
	bool SaveCatalogCache(const CString& json, CString& errorMsg);
	// Returns false if there's no cache yet or it can't be read.
	bool LoadCatalogCache(CString& outJson);

	// A corrupt or missing manifest yields an empty list rather than an error;
	// there's nothing a user can fix about a manifest they can't see.
	std::vector<InstalledPlugin> LoadManifest();
	bool SaveManifest(const std::vector<InstalledPlugin>& plugins, CString& errorMsg);

	// Semicolon-separated list of enabled plugins' folders, for Volatility's
	// -p flag. Empty if no plugin is enabled.
	CString BuildEnabledPluginDirsArg(const std::vector<InstalledPlugin>& plugins);

	// Lower-case hex SHA-256 of data, via Windows CNG (bcrypt.dll - no
	// external dependency).
	CString Sha256Hex(const std::vector<BYTE>& data);

	// Recursively creates a directory path if it doesn't already exist.
	void EnsureDirectoryExists(const CString& path);

	// Current UTC time as "YYYY-MM-DDTHH:MM:SSZ".
	CString CurrentIsoTimestamp();
}
