/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _QD_Video_H_
#define _QD_Video_H_

#include <MacTypes.h>

#ifndef __LP64__
#pragma pack(push, 2)
typedef struct VDSwitchInfoRec {
	SInt16 csMode;
	UInt32 csData;
	UInt16 csPage;
	void *csBaseAddr;
	UInt32 csReserved;
} VDSwitchInfoRec, *VDSwitchInfoPtr;

typedef struct VDResolutionInfoRec {
	UInt32 csPreviousDisplayModeID, csDisplayModeID, csHorizontalPixels, csVerticalLines;
	Fixed csRefreshRate;
	UInt16 csMaxDepthMode;
	UInt32 csResolutionFlags, csReserved[2];
} VDResolutionInfoRec, *VDResolutionInfoPtr;

typedef struct VDTimingInfoRec {
	UInt32 csTimingMode, csTimingReserved, csTimingFormat, csTimingData, csTimingFlags;
} VDTimingInfoRec, *VDTimingInfoPtr;

typedef struct VPBlock {
	SInt32 vpBaseOffset;
	SInt16 vpRowBytes;
	Rect vpBounds;
	SInt16 vpVersion, vpPackType;
	SInt32 vpPackSize;
	Fixed vpHRes, vpVRes;
	SInt16 vpPixelType, vpPixelSize, vpCmpCount, vpCmpSize;
	SInt32 vpPlaneBytes;
} VPBlock, *VPBlockPtr;
#pragma pack(pop)
#endif
#endif
