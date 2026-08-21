#pragma once

// Single source of truth for Vol3tron's version, consumed both by the
// VERSIONINFO resource (Vol3tron.rc) and by the app itself (the welcome
// panel shown when no result tabs are open) - so the two can't drift apart.
#define VER_MAJOR 1
#define VER_MINOR 4
#define VER_PATCH 0
#define VER_BUILD 0

#define VER_STRINGIFY2(x) #x
#define VER_STRINGIFY(x) VER_STRINGIFY2(x)

#define VER_FILEVERSION VER_MAJOR,VER_MINOR,VER_PATCH,VER_BUILD
#define VER_FILEVERSION_STR VER_STRINGIFY(VER_MAJOR) "." VER_STRINGIFY(VER_MINOR) "." VER_STRINGIFY(VER_PATCH)
