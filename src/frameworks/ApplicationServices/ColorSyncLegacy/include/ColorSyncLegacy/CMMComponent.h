/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ColorSyncLegacy_CMMComponent_H_
#define _ColorSyncLegacy_CMMComponent_H_

#include <ColorSyncLegacy/CMApplication.h>
#include <stddef.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef enum CMFloatBitmapFlags {
	kCMFloatBitmapFlagsNone = 0,
	kCMFloatBitmapFlagsAlpha = 1,
	kCMFloatBitmapFlagsAlphaPremul = 2,
	kCMFloatBitmapFlagsRangeClipped = 4
} CMFloatBitmapFlags;

#pragma pack(push, 2)
typedef struct CMFloatBitmap {
	unsigned long version;
	float *buffers[16];
	size_t height, width;
	ptrdiff_t rowStride, colStride;
	OSType space;
	CMFloatBitmapFlags flags;
} CMFloatBitmap;
#pragma pack(pop)

CMError CMMOpen(UInt32 *cmmStorage, void *cmmInstance);
CMError CMMClose(UInt32 *cmmStorage);
CMError NCMMInit(UInt32 *cmmStorage, CMProfileRef srcProfile, CMProfileRef dstProfile);
CMError CMMMatchColors(UInt32 *cmmStorage, CMColor *colors, UInt32 count);
CMError CMMCheckColors(UInt32 *cmmStorage, CMColor *colors, UInt32 count, UInt8 *result);
CMError CMMValidateProfile(UInt32 *cmmStorage, CMProfileRef prof, Boolean *valid);
CMError CMMMatchBitmap(UInt32 *cmmStorage, CMBitmap *bitmap, CMBitmapCallBackUPP progressProc, void *refCon, CMBitmap *matchedBitmap);
CMError CMMCheckBitmap(UInt32 *cmmStorage, const CMBitmap *bitmap, CMBitmapCallBackUPP progressProc, void *refCon, CMBitmap *resultBitmap);
CMError CMMMatchFloatBitmap(UInt32 *cmmStorage, const CMFloatBitmap *bitmap, CMFloatBitmap *resultBitmap);
CMError CMMConcatInit(UInt32 *cmmStorage, CMConcatProfileSet *profileSet);
CMError NCMMConcatInit(UInt32 *cmmStorage, NCMConcatProfileSet *profileSet, CMConcatCallBackUPP proc, void *refCon);
CMError CMMSetProperties(UInt32 *cmmStorage, CMWorldRef cw, CFStringRef requestedKey);
CMError CMMNewLinkProfile(UInt32 *cmmStorage, CMProfileRef *prof, const CMProfileLocation *targetLocation, CMConcatProfileSet *profileSet);
CMError NCMMNewLinkProfile(UInt32 *cmmStorage, CMProfileRef prof, NCMConcatProfileSet *profileSet, CMConcatCallBackUPP proc, void *refCon);
CMError CMMGetPS2ColorSpace(UInt32 *cmmStorage, CMProfileRef srcProf, UInt32 flags, CMFlattenUPP proc, void *refCon);
CMError CMMGetPS2ColorRenderingIntent(UInt32 *cmmStorage, CMProfileRef srcProf, UInt32 flags, CMFlattenUPP proc, void *refCon);
CMError CMMGetPS2ColorRendering(UInt32 *cmmStorage, CMProfileRef srcProf, CMProfileRef dstProf, UInt32 flags, CMFlattenUPP proc, void *refCon);
CMError CMMGetPS2ColorRenderingVMSize(UInt32 *cmmStorage, CMProfileRef srcProf, CMProfileRef dstProf, UInt32 *vmSize);

#ifdef __cplusplus
}
#endif
#endif
#endif
