#pragma once

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "targetver.h"

#define _ATL_CSTRING_EXPLICIT_CONSTRUCTORS

// Only the headers Vol3tron actually needs: plain dialog/control-based MFC.
// afxdisp.h (OLE automation), afxdtctl.h (date-time picker/IP controls) and
// afxcontrolbars.h (ribbons/toolbars/docking panes) are deliberately left
// out since nothing here uses them, and pulling them in bloats the
// statically-linked executable with unused MFC feature-pack code.
#include <afxwin.h>
#include <afxext.h>
#include <afxdialogex.h>
#ifndef _AFX_NO_AFXCMN_SUPPORT
#include <afxcmn.h>
#endif
