/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <ColorSyncLegacy/CMTypes.h>
#include <CarbonCore/MixedModeCallable.h>

CMBitmapCallBackUPP NewCMBitmapCallBackUPP(CMBitmapCallBackProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeCMBitmapCallBackUPP(CMBitmapCallBackUPP userUPP) { }

Boolean InvokeCMBitmapCallBackUPP(long progress, void *refCon, CMBitmapCallBackUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(progress, refCon);
}

CMConcatCallBackUPP NewCMConcatCallBackUPP(CMConcatCallBackProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeCMConcatCallBackUPP(CMConcatCallBackUPP userUPP) { }

Boolean InvokeCMConcatCallBackUPP(long progress, void *refCon, CMConcatCallBackUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(progress, refCon);
}

CMFlattenUPP NewCMFlattenUPP(CMFlattenProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeCMFlattenUPP(CMFlattenUPP userUPP) { }

OSErr InvokeCMFlattenUPP(SInt32 command, SInt32 *size, void *data, void *refCon, CMFlattenUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(command, size, data, refCon);
}

CMProfileAccessUPP NewCMProfileAccessUPP(CMProfileAccessProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeCMProfileAccessUPP(CMProfileAccessUPP userUPP) { }

OSErr InvokeCMProfileAccessUPP(long command, long offset, long *size, void *data, void *refCon, CMProfileAccessUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(command, offset, size, data, refCon);
}
#endif
