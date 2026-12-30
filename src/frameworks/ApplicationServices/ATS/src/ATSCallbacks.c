/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <ATS/ATSTypes.h>
#include <ATS/ATSLayoutTypes.h>
#include <CarbonCore/MixedModeCallable.h>

FMFontFamilyCallbackFilterUPP NewFMFontFamilyCallbackFilterUPP(FMFontFamilyCallbackFilterProcPtr userRoutine)
{
	return userRoutine;
}

FMFontCallbackFilterUPP NewFMFontCallbackFilterUPP(FMFontCallbackFilterProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeFMFontFamilyCallbackFilterUPP(FMFontFamilyCallbackFilterUPP userUPP) { }

void DisposeFMFontCallbackFilterUPP(FMFontCallbackFilterUPP userUPP) { }

OSStatus InvokeFMFontFamilyCallbackFilterUPP(FMFontFamily iFontFamily, void *iRefCon, FMFontFamilyCallbackFilterUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(iFontFamily, iRefCon);
}

OSStatus InvokeFMFontCallbackFilterUPP(FMFont iFont, void *iRefCon, FMFontCallbackFilterUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(iFont, iRefCon);
}

ATSUDirectLayoutOperationOverrideUPP NewATSUDirectLayoutOperationOverrideUPP(ATSUDirectLayoutOperationOverrideProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSUDirectLayoutOperationOverrideUPP(ATSUDirectLayoutOperationOverrideUPP userUPP) { }

OSStatus InvokeATSUDirectLayoutOperationOverrideUPP(ATSULayoutOperationSelector iCurrentOperation, ATSULineRef iLineRef, UInt32 iRefCon, void *iOperationCallbackParameterPtr, ATSULayoutOperationCallbackStatus *oCallbackStatus, ATSUDirectLayoutOperationOverrideUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(iCurrentOperation, iLineRef, iRefCon, iOperationCallbackParameterPtr, oCallbackStatus);
}
#endif
