//{{NO_DEPENDENCIES}}
// Vol3tron resource identifiers
#pragma once

#include <afxres.h>

// Icons
#define IDR_MAINFRAME                   128

// Bitmaps
#define IDB_BANNER                      130
#define IDB_LOGO                        131

// Dialogs
#define IDD_VOL3TRON_DIALOG            102
#define IDD_ABOUTBOX                    103
#define IDD_SETTINGS_DIALOG             104
#define IDD_PLUGIN_MANAGER_DIALOG       105
#define IDD_PLUGIN_CATALOG_DIALOG       106
#define IDD_BATCH_RUN_DIALOG            107

#define IDR_MAINMENU                    200
#define IDR_TAB_CONTEXTMENU              201

// Main dialog controls
#define IDC_EDIT_IMAGE                 1000
#define IDC_BTN_BROWSE                 1001
#define IDC_COMBO_PLUGIN               1002
#define IDC_EDIT_ARGS                  1003
#define IDC_BTN_RUN                    1004
#define IDC_BTN_CANCEL                 1005
#define IDC_BTN_SETTINGS               1006
#define IDC_TAB_RESULTS                1007
#define IDC_LIST_HISTORY               1008
#define IDC_STATIC_STATUS              1009
#define IDC_EDIT_FILTER                1010
#define IDC_BTN_CLOSETAB               1011
#define IDC_STATIC_IMAGE_LABEL         1012
#define IDC_STATIC_PLUGIN_LABEL        1013
#define IDC_STATIC_ARGS_LABEL          1014
#define IDC_STATIC_FILTER_LABEL        1015
#define IDC_STATIC_HISTORY_LABEL       1016
#define IDC_COMBO_PLATFORM             1017
#define IDC_STATIC_PLATFORM_LABEL      1018
#define IDC_PROGRESS_RUN               1019
#define IDC_STATIC_BANNER              1020
#define IDC_PROGRESS_PLATFORM          1021

// Settings dialog controls
#define IDC_RADIO_VOLEXE                1100
#define IDC_EDIT_VOLEXE                 1101
#define IDC_BTN_BROWSE_VOLEXE           1102
#define IDC_RADIO_SCRIPT                1103
#define IDC_STATIC_SCRIPT_PY_LABEL      1104
#define IDC_EDIT_SCRIPT_PYTHON          1105
#define IDC_BTN_BROWSE_SCRIPT_PYTHON    1106
#define IDC_EDIT_VOLSCRIPT              1107
#define IDC_BTN_BROWSE_VOLSCRIPT        1108
#define IDC_EDIT_SYMBOLPATH             1109
#define IDC_BTN_BROWSE_SYMBOLPATH       1110
#define IDC_EDIT_EXTRAGLOBALARGS        1111
#define IDC_STATIC_SYM_LABEL            1112
#define IDC_STATIC_EXTRA_LABEL          1113
#define IDC_EDIT_CATALOG_URL            1114
#define IDC_STATIC_CATALOG_URL_LABEL    1115
#define IDC_STATIC_DUMPDIR_LABEL        1116
#define IDC_EDIT_DUMPDIR                1117
#define IDC_BTN_BROWSE_DUMPDIR          1118
#define IDC_CHECK_AUTOANALYZE           1119
#define IDC_CHECK_UPDATES               1120
#define IDC_CHECK_CACHERESULTS          1121
#define IDC_CHECK_AUTODETECTPLATFORM    1122

// Plugin Manager dialog controls
#define IDC_LIST_PLUGINS                1200
#define IDC_BTN_BROWSE_CATALOG          1201
#define IDC_BTN_IMPORT_LOCAL            1202
#define IDC_BTN_REMOVE_PLUGIN           1203
#define IDC_STATIC_PLUGIN_INFO          1204
#define IDC_STATIC_PLUGINS_DIR          1205

// Plugin Catalog dialog controls
#define IDC_LIST_CATALOG                1250
#define IDC_BTN_INSTALL_SELECTED        1251
#define IDC_STATIC_CATALOG_STATUS       1252
#define IDC_EDIT_CATALOG_FETCH_URL      1253
#define IDC_BTN_FETCH_CATALOG           1254

// About dialog controls
#define IDC_STATIC_LOGO                 1300
#define IDC_STATIC_ABOUT_TITLE          1301
#define IDC_STATIC_ABOUT_VERSION        1302
#define IDC_STATIC_ABOUT_DESC           1303
#define IDC_STATIC_ABOUT_DISCLAIMER     1304
#define IDC_STATIC_ABOUT_SEP            1305

// Batch Run dialog controls
#define IDC_LIST_BATCH                  1310
#define IDC_PROGRESS_BATCH              1311
#define IDC_STATIC_BATCH_STATUS         1312
#define IDC_BTN_BATCH_SAVEZIP           1314

// Commands
#define ID_FILE_OPENIMAGE              32771
#define ID_FILE_EXPORTCSV              32772
#define ID_FILE_EXPORTALL              32773
#define ID_FILE_EXPORTTEXT             32781
#define ID_FILE_EXPORTPDF              32782
#define ID_FILE_EXPORTALL_TEXT         32783
#define ID_FILE_EXPORTALL_PDF          32784
#define ID_FILE_EXPORTJSON             32787
#define ID_FILE_EXPORTALL_JSON         32788
#define ID_RUN_RUNPLUGIN               32774
#define ID_RUN_CANCEL                  32775
#define ID_VIEW_CLEARHISTORY           32776
#define ID_SETTINGS_OPEN               32777
#define ID_TAB_CLOSE                   32778
#define ID_TOOLS_PLUGINS               32779
#define ID_TOOLS_CHECKENV              32780
#define ID_HELP_CHECKFORUPDATES        32786
#define ID_TOOLS_CLEARCACHE            32789
#define ID_FILE_RECENT_PLACEHOLDER     32790
#define ID_RUN_RUNALLZIP               32792
#define ID_HELP_VISITGITHUB            32793

// Reserved range for dynamically-populated Recent Images menu entries
// (rebuilt at runtime by RebuildRecentImagesMenu - not a fixed .rc menu
// item, so there's nothing to declare per-slot here beyond the base).
#define ID_FILE_RECENT_BASE            33000
#define ID_FILE_RECENT_MAX_COUNT       10

#ifdef APSTUDIO_INVOKED
#ifndef APSTUDIO_READONLY_SYMBOLS
#define _APS_NEXT_RESOURCE_VALUE       209
#define _APS_NEXT_COMMAND_VALUE        32794
#define _APS_NEXT_CONTROL_VALUE        1315
#define _APS_NEXT_SYMED_VALUE          110
#endif
#endif
