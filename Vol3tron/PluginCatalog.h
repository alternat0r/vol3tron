#pragma once

#include <vector>
#include <afxstr.h>

// A curated, static list of common Volatility 3 plugin names. This is not
// exhaustive (Volatility 3 can enumerate plugins dynamically via `-h`), but
// it covers the plugins analysts reach for most often across Windows,
// Linux and Mac, and it seeds the plugin combo box so it can be searched.
// Users can still type any plugin name that isn't in this list.
namespace PluginCatalog
{
	const std::vector<CString>& GetPlugins();
}
