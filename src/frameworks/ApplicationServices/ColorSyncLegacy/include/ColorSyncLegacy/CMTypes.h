/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ColorSyncLegacy_CMTypes_H_
#define _ColorSyncLegacy_CMTypes_H_

#include <MacTypes.h>

typedef struct OpaqueCMProfileRef* CMProfileRef;
typedef Boolean (*CMProfileFilterProcPtr)(CMProfileRef prof, void* refCon);
typedef CMProfileFilterProcPtr CMProfileFilterUPP;
typedef OSErr (*CMFlattenProcPtr)(SInt32 command, SInt32 *size, void *data, void *refCon);
typedef CMFlattenProcPtr CMFlattenUPP;

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef long CMError;
typedef struct OpaqueCMWorldRef *CMWorldRef;
typedef struct OpaqueCMMatchRef *CMMatchRef;

typedef UInt32 CMChromaticAdaptation;
enum {
	cmUseDefaultChromaticAdaptation,
	cmLinearChromaticAdaptation,
	cmVonKriesChromaticAdaptation,
	cmBradfordChromaticAdaptation
};

typedef Boolean (*CMBitmapCallBackProcPtr)(long progress, void *refCon);
typedef Boolean (*CMConcatCallBackProcPtr)(long progress, void *refCon);
typedef OSErr (*CMProfileAccessProcPtr)(long command, long offset, long *size, void *data, void *refCon);
typedef CMBitmapCallBackProcPtr CMBitmapCallBackUPP;
typedef CMConcatCallBackProcPtr CMConcatCallBackUPP;
typedef CMProfileAccessProcPtr CMProfileAccessUPP;

#pragma pack(push, 2)
typedef struct CMXYZColor {
	UInt16 X, Y, Z;
} CMXYZColor;

typedef struct CMFixedXYZColor {
	Fixed X, Y, Z;
} CMFixedXYZColor;
#pragma pack(pop)

CMBitmapCallBackUPP NewCMBitmapCallBackUPP(CMBitmapCallBackProcPtr userRoutine);
void DisposeCMBitmapCallBackUPP(CMBitmapCallBackUPP userUPP);
Boolean InvokeCMBitmapCallBackUPP(long progress, void *refCon, CMBitmapCallBackUPP userUPP);
CMConcatCallBackUPP NewCMConcatCallBackUPP(CMConcatCallBackProcPtr userRoutine);
void DisposeCMConcatCallBackUPP(CMConcatCallBackUPP userUPP);
Boolean InvokeCMConcatCallBackUPP(long progress, void *refCon, CMConcatCallBackUPP userUPP);
CMFlattenUPP NewCMFlattenUPP(CMFlattenProcPtr userRoutine);
void DisposeCMFlattenUPP(CMFlattenUPP userUPP);
OSErr InvokeCMFlattenUPP(SInt32 command, SInt32 *size, void *data, void *refCon, CMFlattenUPP userUPP);
CMProfileAccessUPP NewCMProfileAccessUPP(CMProfileAccessProcPtr userRoutine);
void DisposeCMProfileAccessUPP(CMProfileAccessUPP userUPP);
OSErr InvokeCMProfileAccessUPP(long command, long offset, long *size, void *data, void *refCon, CMProfileAccessUPP userUPP);

CMProfileFilterUPP NewCMProfileFilterUPP(CMProfileFilterProcPtr userRoutine);
void DisposeCMProfileFilterUPP(CMProfileFilterUPP userUPP);
Boolean InvokeCMProfileFilterUPP(CMProfileRef prof, void *refCon, CMProfileFilterUPP userUPP);

#ifdef __cplusplus
}
#endif
#endif
#endif
