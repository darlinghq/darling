/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ATS_ATSTypes_H_
#define _ATS_ATSTypes_H_

#include <MacTypes.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 FMFont;
typedef SInt16 FMFontFamily;
typedef SInt16 FMFontStyle;

typedef OSStatus (*FMFontFamilyCallbackFilterProcPtr)(FMFontFamily iFontFamily, void *iRefCon);
typedef OSStatus (*FMFontCallbackFilterProcPtr)(FMFont iFont, void *iRefCon);
typedef FMFontFamilyCallbackFilterProcPtr FMFontFamilyCallbackFilterUPP;
typedef FMFontCallbackFilterProcPtr FMFontCallbackFilterUPP;

FMFontFamilyCallbackFilterUPP NewFMFontFamilyCallbackFilterUPP(FMFontFamilyCallbackFilterProcPtr userRoutine);
FMFontCallbackFilterUPP NewFMFontCallbackFilterUPP(FMFontCallbackFilterProcPtr userRoutine);
void DisposeFMFontFamilyCallbackFilterUPP(FMFontFamilyCallbackFilterUPP userUPP);
void DisposeFMFontCallbackFilterUPP(FMFontCallbackFilterUPP userUPP);
OSStatus InvokeFMFontFamilyCallbackFilterUPP(FMFontFamily iFontFamily, void *iRefCon, FMFontFamilyCallbackFilterUPP userUPP);
OSStatus InvokeFMFontCallbackFilterUPP(FMFont iFont, void *iRefCon, FMFontCallbackFilterUPP userUPP);

#ifdef __cplusplus
}
#endif
#endif
#endif
