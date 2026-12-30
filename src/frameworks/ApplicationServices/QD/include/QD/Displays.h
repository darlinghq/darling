/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_Displays_H_
#define _QD_Displays_H_

#include <CoreServices/CoreServices.h>
#include <QD/QD.h>
#include <QD/Video.h>
#include <ColorSyncLegacy/CMTypes.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 DisplayIDType;
typedef unsigned long DMListIndexType;
typedef UInt32 DMFidelityType;

#pragma pack(push, 2)
typedef struct DMDisplayTimingInfoRec {
	UInt32 timingInfoVersion, timingInfoAttributes;
	SInt32 timingInfoRelativeQuality, timingInfoRelativeDefault;
	UInt32 timingInfoReserved[16];
} DMDisplayTimingInfoRec, *DMDisplayTimingInfoPtr;

typedef struct DMComponentListEntryRec {
	DisplayIDType itemID;
	Component itemComponent;
	ComponentDescription itemDescription;
	ResType itemClass;
	DMFidelityType itemFidelity;
	ResType itemSubClass;
	Point itemSort;
	unsigned long itemFlags;
	ResType itemReserved;
	unsigned long itemFuture1, itemFuture2, itemFuture3, itemFuture4;
} DMComponentListEntryRec, *DMComponentListEntryPtr;

typedef struct DMDepthInfoRec {
	VDSwitchInfoPtr depthSwitchInfo;
	VPBlockPtr depthVPBlock;
	UInt32 depthFlags, depthReserved1, depthReserved2;
} DMDepthInfoRec, *DMDepthInfoPtr;

typedef struct DMDepthInfoBlockRec {
	unsigned long depthBlockCount;
	DMDepthInfoPtr depthVPBlock;
	unsigned long depthBlockFlags, depthBlockReserved1, depthBlockReserved2;
} DMDepthInfoBlockRec, *DMDepthInfoBlockPtr;

typedef struct DMDisplayModeListEntryRec {
	UInt32 displayModeFlags;
	VDSwitchInfoPtr displayModeSwitchInfo;
	VDResolutionInfoPtr displayModeResolutionInfo;
	VDTimingInfoPtr displayModeTimingInfo;
	DMDepthInfoBlockPtr displayModeDepthBlockInfo;
	UInt32 displayModeVersion;
	StringPtr displayModeName;
	DMDisplayTimingInfoPtr displayModeDisplayInfo;
} DMDisplayModeListEntryRec, *DMDisplayModeListEntryPtr;

typedef struct DisplayListEntryRec {
	GDHandle displayListEntryGDevice;
	DisplayIDType displayListEntryDisplayID;
	UInt32 displayListEntryIncludeFlags;
	UInt32 displayListEntryReserved1, displayListEntryReserved2, displayListEntryReserved3;
	UInt32 displayListEntryReserved4, displayListEntryReserved5;
} DisplayListEntryRec, *DisplayListEntryPtr;

typedef struct DMProfileListEntryRec {
	CMProfileRef profileRef;
	Ptr profileReserved1, profileReserved2, profileReserved3;
} DMProfileListEntryRec, *DMProfileListEntryPtr;
#pragma pack(pop)

enum {
	kDisplayTimingInfoVersionZero = 1,
	kDisplayTimingInfoReservedCountVersionZero = 16,
	kDisplayModeEntryVersionZero = 0,
	kDisplayModeEntryVersionOne = 1,
	kIncludeOnlineActiveDisplaysMask = 1 << 0,
	kIncludeOnlineDisabledDisplaysMask = 1 << 1,
	kIncludeOfflineDisplaysMask = 1 << 2,
	kIncludeOfflineDummyDisplaysMask = 1 << 3,
	kIncludeHardwareMirroredDisplaysMask = 1 << 4
};

typedef void (*DMNotificationProcPtr)(AppleEvent *theEvent);
typedef void (*DMExtendedNotificationProcPtr)(void *userData, short theMessage, void *notifyData);
typedef void (*DMComponentListIteratorProcPtr)(void *userData, DMListIndexType itemIndex, DMComponentListEntryPtr componentInfo);
typedef void (*DMDisplayModeListIteratorProcPtr)(void *userData, DMListIndexType itemIndex, DMDisplayModeListEntryPtr displaymodeInfo);
typedef void (*DMProfileListIteratorProcPtr)(void *userData, DMListIndexType itemIndex, DMProfileListEntryPtr profileInfo);
typedef void (*DMDisplayListIteratorProcPtr)(void *userData, DMListIndexType itemIndex, DisplayListEntryPtr displaymodeInfo);
typedef DMNotificationProcPtr DMNotificationUPP;
typedef DMExtendedNotificationProcPtr DMExtendedNotificationUPP;
typedef DMComponentListIteratorProcPtr DMComponentListIteratorUPP;
typedef DMDisplayModeListIteratorProcPtr DMDisplayModeListIteratorUPP;
typedef DMProfileListIteratorProcPtr DMProfileListIteratorUPP;
typedef DMDisplayListIteratorProcPtr DMDisplayListIteratorUPP;

DMDisplayModeListIteratorUPP NewDMDisplayModeListIteratorUPP(DMDisplayModeListIteratorProcPtr userRoutine);
void DisposeDMDisplayModeListIteratorUPP(DMDisplayModeListIteratorUPP userUPP);
DMNotificationUPP NewDMNotificationUPP(DMNotificationProcPtr userRoutine);
DMExtendedNotificationUPP NewDMExtendedNotificationUPP(DMExtendedNotificationProcPtr userRoutine);
DMComponentListIteratorUPP NewDMComponentListIteratorUPP(DMComponentListIteratorProcPtr userRoutine);
DMProfileListIteratorUPP NewDMProfileListIteratorUPP(DMProfileListIteratorProcPtr userRoutine);
DMDisplayListIteratorUPP NewDMDisplayListIteratorUPP(DMDisplayListIteratorProcPtr userRoutine);
void DisposeDMNotificationUPP(DMNotificationUPP userUPP);
void DisposeDMExtendedNotificationUPP(DMExtendedNotificationUPP userUPP);
void DisposeDMComponentListIteratorUPP(DMComponentListIteratorUPP userUPP);
void DisposeDMProfileListIteratorUPP(DMProfileListIteratorUPP userUPP);
void DisposeDMDisplayListIteratorUPP(DMDisplayListIteratorUPP userUPP);
void InvokeDMNotificationUPP(AppleEvent *theEvent, DMNotificationUPP userUPP);
void InvokeDMExtendedNotificationUPP(void *userData, short theMessage, void *notifyData, DMExtendedNotificationUPP userUPP);
void InvokeDMComponentListIteratorUPP(void *userData, DMListIndexType itemIndex, DMComponentListEntryPtr componentInfo, DMComponentListIteratorUPP userUPP);
void InvokeDMDisplayModeListIteratorUPP(void *userData, DMListIndexType itemIndex, DMDisplayModeListEntryPtr displaymodeInfo, DMDisplayModeListIteratorUPP userUPP);
void InvokeDMProfileListIteratorUPP(void *userData, DMListIndexType itemIndex, DMProfileListEntryPtr profileInfo, DMProfileListIteratorUPP userUPP);
void InvokeDMDisplayListIteratorUPP(void *userData, DMListIndexType itemIndex, DisplayListEntryPtr displaymodeInfo, DMDisplayListIteratorUPP userUPP);

#ifdef __cplusplus
}
#endif
#endif
#endif
