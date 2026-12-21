/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The Display Manager's mode calls for the screens of this process (32-bit only, as the Display Manager is): the list of the display modes of a
// screen, the check of a mode and depth, and the switch to one. The Display Manager sat above the video drivers; here the screens are the devices of
// QDDevices.c, over the CoreGraphics displays, so the calls are made on those: a screen has the one mode it is in (its device's rectangle, which a
// classic program that has the classic screen sees at the size of that screen), and a switch to that mode succeeds (with the depth set by SetDepth);
// any other switch is not made, as the screen of a process is not the host's display.
// Reference: the Display Manager Reference (Technical Note and SDK header Displays.h, the Mac OS Display Manager 2.0), Inside Macintosh: Imaging With
// QuickDraw, "Graphics Devices". The result codes are those of MacErrors.h.
#ifndef __LP64__

#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CoreGraphics/CGDirectDisplay.h>
#include <QD/QD.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern CGDirectDisplayID QDGetCGDirectDisplayID(GDHandle gdh);
extern GDHandle DMGetFirstScreenDevice(Boolean activeOnly);
extern GDHandle DMGetNextScreenDevice(GDHandle theDevice, Boolean activeOnly);

#pragma pack(push, 2)
// Video.h: the records a mode entry points at (mac68k alignment)
typedef struct { SInt16 csMode; UInt32 csData; UInt16 csPage; void* csBaseAddr; UInt32 csReserved; } VDSwitchInfoRec;
typedef struct { UInt32 csPreviousDisplayModeID, csDisplayModeID, csHorizontalPixels, csVerticalLines; Fixed csRefreshRate; UInt16 csMaxDepthMode;
	UInt32 csResolutionFlags, csReserved[2]; } VDResolutionInfoRec;
typedef struct { UInt32 csTimingMode, csTimingReserved, csTimingFormat, csTimingData, csTimingFlags; } VDTimingInfoRec;
// Video.h: VPBlock, what a program reads of a mode at a depth: its bounds and its pixel format
typedef struct { SInt32 vpBaseOffset; SInt16 vpRowBytes; Rect vpBounds; SInt16 vpVersion, vpPackType; SInt32 vpPackSize; Fixed vpHRes, vpVRes;
	SInt16 vpPixelType, vpPixelSize, vpCmpCount, vpCmpSize; SInt32 vpPlaneBytes; } VPBlock;
typedef struct { VDSwitchInfoRec* depthSwitchInfo; void* depthVPBlock; UInt32 depthFlags, depthReserved1, depthReserved2; } DMDepthInfoRec;
typedef struct { UInt32 depthBlockCount; DMDepthInfoRec* depthVPBlock; UInt32 depthBlockFlags, depthBlockReserved1, depthBlockReserved2; } DMDepthInfoBlockRec;
typedef struct { UInt32 timingInfoVersion, timingInfoAttributes; SInt32 timingInfoRelativeQuality, timingInfoRelativeDefault; UInt32 timingInfoReserved[16]; } DMDisplayTimingInfoRec;
typedef struct {
	UInt32 displayModeFlags;
	VDSwitchInfoRec* displayModeSwitchInfo;
	VDResolutionInfoRec* displayModeResolutionInfo;
	VDTimingInfoRec* displayModeTimingInfo;
	DMDepthInfoBlockRec* displayModeDepthBlockInfo;
	UInt32 displayModeVersion;
	unsigned char* displayModeName;
	DMDisplayTimingInfoRec* displayModeDisplayInfo;
} DMDisplayModeListEntryRec;
#pragma pack(pop)

typedef UInt32 DisplayIDType;
typedef UInt32 DMListIndexType;
typedef void* DMListType;
typedef void (*DMDisplayModeListIteratorProcPtr)(void* userData, DMListIndexType itemIndex, DMDisplayModeListEntryRec* displaymodeInfo);
typedef DMDisplayModeListIteratorProcPtr DMDisplayModeListIteratorUPP;

enum {
	kDepthMode1 = 128,            // Video.h: the depth modes, 1, 2, 4, 8, 16 and 32 bits a pixel
	kDisplayModeEntryVersionOne = 1,
	kDisplayTimingInfoVersionZero = 1,
	kMaxModes = 16,
	kModeIDBase = 0x80            // the display mode IDs of the list: kModeIDBase + the position in the list
};

struct Mode {
	DMDisplayModeListEntryRec entry;
	VDSwitchInfoRec switchInfo;
	VDResolutionInfoRec resolution;
	VDTimingInfoRec timing;
	DMDepthInfoBlockRec depthBlock;
	DMDepthInfoRec depths[6];
	VDSwitchInfoRec depthSwitch[6];
	VPBlock depthParams[6];
	DMDisplayTimingInfoRec display;
	unsigned char name[32];
};

struct ModeList {
	DisplayIDType display;
	DMListIndexType count;
	struct Mode modes[kMaxModes];
};

static short depthOfMode(UInt32 depthMode)
{
	return depthMode >= kDepthMode1 && depthMode < kDepthMode1 + 6 ? (short) (1 << (depthMode - kDepthMode1)) : 0;
}

static UInt32 modeOfDepth(short depth)
{
	for (UInt32 i = 0; i < 6; i++)
		if ((1 << i) == depth)
			return kDepthMode1 + i;
	return 0;
}

static GDHandle deviceOfDisplay(DisplayIDType display)
{
	for (GDHandle d = DMGetFirstScreenDevice(false); d; d = DMGetNextScreenDevice(d, false))
		if (QDGetCGDirectDisplayID(d) == display)
			return d;
	return NULL;
}

static void addMode(struct ModeList* list, unsigned width, unsigned height, Fixed refresh, GDHandle device)
{
	if (list->count >= kMaxModes)
		return;
	for (DMListIndexType i = 0; i < list->count; i++)
		if (list->modes[i].resolution.csHorizontalPixels == width && list->modes[i].resolution.csVerticalLines == height)
			return;
	struct Mode* m = &list->modes[list->count];
	UInt32 id = kModeIDBase + list->count;
	short maxDepth = 0;

	memset(m, 0, sizeof(*m));
	m->resolution.csPreviousDisplayModeID = list->count ? id - 1 : 0;
	m->resolution.csDisplayModeID = id;
	m->resolution.csHorizontalPixels = width;
	m->resolution.csVerticalLines = height;
	m->resolution.csRefreshRate = refresh;
	m->switchInfo.csMode = 0;
	m->switchInfo.csData = id;
	// the depths the device has, in the order of the depth modes
	for (short depth = 1, n = 0; depth <= 32; depth <<= 1) {
		if (!device || !HasDepth(device, depth, 0, 0))
			continue;
		m->depthSwitch[n].csMode = (SInt16) modeOfDepth(depth);
		m->depthSwitch[n].csData = id;
		m->depths[n].depthSwitchInfo = &m->depthSwitch[n];
		// the size of the mode and the pixel format of the depth: indexed pixels up to 8 bits, direct pixels (components of 5 bits at
		// 16 bits, of 8 bits at 32) above
		VPBlock* vp = &m->depthParams[n];

		vp->vpRowBytes = (SInt16) (width * (unsigned) depth / 8);
		vp->vpBounds.right = (short) width;
		vp->vpBounds.bottom = (short) height;
		vp->vpHRes = vp->vpVRes = 72 << 16;
		vp->vpPixelType = depth <= 8 ? 0 : 16;
		vp->vpPixelSize = depth;
		vp->vpCmpCount = depth <= 8 ? 1 : 3;
		vp->vpCmpSize = depth <= 8 ? depth : depth == 16 ? 5 : 8;
		m->depths[n].depthVPBlock = vp;
		maxDepth = (short) modeOfDepth(depth);
		n++;
		m->depthBlock.depthBlockCount = (UInt32) n;
	}
	m->switchInfo.csMode = maxDepth;
	m->resolution.csMaxDepthMode = (UInt16) maxDepth;
	m->depthBlock.depthVPBlock = m->depths;
	m->display.timingInfoVersion = kDisplayTimingInfoVersionZero;
	m->display.timingInfoRelativeQuality = 0;
	snprintf((char*) m->name + 1, sizeof(m->name) - 1, "%ux%u", width, height);
	m->name[0] = (unsigned char) strlen((char*) m->name + 1);
	m->entry.displayModeSwitchInfo = &m->switchInfo;
	m->entry.displayModeResolutionInfo = &m->resolution;
	m->entry.displayModeTimingInfo = &m->timing;
	m->entry.displayModeDepthBlockInfo = &m->depthBlock;
	m->entry.displayModeVersion = kDisplayModeEntryVersionOne;
	m->entry.displayModeName = m->name;
	m->entry.displayModeDisplayInfo = &m->display;
	list->count++;
}

OSErr DMGetDisplayIDByGDevice(GDHandle displayDevice, DisplayIDType* displayID, Boolean failToMain)
{
	if (!displayID)
		return paramErr;
	CGDirectDisplayID id = displayDevice && *displayDevice && TestDeviceAttribute(displayDevice, 13) ? QDGetCGDirectDisplayID(displayDevice) : 0;

	if (!id && failToMain)
		id = CGMainDisplayID();
	*displayID = id;
	return id ? noErr : kDMDisplayNotFoundErr;
}

// DMGetGDeviceByDisplayID(displayID, device, failToMain): the graphics device of a display. A display that has none gives the main device when
// failToMain is set, and kDMDisplayNotFoundErr (with a NULL device) when it is not.
OSErr DMGetGDeviceByDisplayID(DisplayIDType displayID, GDHandle* displayDevice, Boolean failToMain)
{
	if (!displayDevice)
		return paramErr;
	GDHandle device = deviceOfDisplay(displayID);

	if (!device && failToMain)
		device = DMGetFirstScreenDevice(false);
	*displayDevice = device;
	return device ? noErr : kDMDisplayNotFoundErr;
}

// DMBeginConfigureDisplays(state) and DMEndConfigureDisplays(state): the bracket of a change of the screens (the state handle of the
// calls in between). The screens are not changed by a program here, so the state is an empty handle that the end call disposes of.
OSErr DMBeginConfigureDisplays(Handle* displayState)
{
	if (!displayState)
		return paramErr;
	*displayState = NewHandleClear(sizeof(UInt32));
	return *displayState ? noErr : memFullErr;
}

OSErr DMEndConfigureDisplays(Handle displayState)
{
	if (displayState)
		DisposeHandle(displayState);
	return noErr;
}

OSErr DMNewDisplayModeList(DisplayIDType displayID, unsigned long modeListFlags, unsigned long reserved, DMListIndexType* displayModeCount,
	DMListType* displayModeList)
{
	GDHandle device = deviceOfDisplay(displayID);

	if (!displayModeCount || !displayModeList)
		return paramErr;
	if (!device)
		return kDMDisplayNotFoundErr;
	struct ModeList* list = calloc(1, sizeof(*list));

	if (!list)
		return memFullErr;
	list->display = displayID;
	// the one mode the screen is in
	Rect r = (*device)->gdRect;

	addMode(list, (unsigned) (r.right - r.left), (unsigned) (r.bottom - r.top), 60 << 16, device);
	*displayModeCount = list->count;
	*displayModeList = list;
	return noErr;
}

OSErr DMGetIndexedDisplayModeFromList(DMListType panelList, DMListIndexType itemIndex, unsigned long reserved, DMDisplayModeListIteratorUPP listIterator,
	void* userData)
{
	struct ModeList* list = panelList;

	if (!list || !listIterator)
		return paramErr;
	if (itemIndex >= list->count)
		return kDMNotFoundErr;
	// the iterator is a program's UPP, which a PowerPC program gives as a transition vector (CarbonCore/MixedModeCallable.h)
	_MixedModeCallableProc(listIterator)(userData, itemIndex, &list->modes[itemIndex].entry);
	return noErr;
}

OSErr DMDisposeList(DMListType panelList)
{
	free(panelList);
	return noErr;
}

// The mode the screen of the device is in: the size of its rectangle (every mode of the list is checked against it)
static Boolean modeIsCurrent(GDHandle device, UInt32 mode)
{
	DMListType list;
	DMListIndexType count;
	Boolean current = false;

	if (DMNewDisplayModeList(QDGetCGDirectDisplayID(device), 0, 0, &count, &list) != noErr)
		return false;
	for (DMListIndexType i = 0; i < count && !current; i++)
		current = ((struct ModeList*) list)->modes[i].resolution.csDisplayModeID == mode;
	DMDisposeList(list);
	return current;
}

// DMGetDisplayMode(device, switchInfo): the mode the screen is in, as the record that DMSetDisplayMode and the video driver take back: the
// depth mode (csMode), the display mode (csData: the ID of the mode in the list of the screen) and the base address of the pixels (csBaseAddr, which
// the pixel map of the device gives). The screen is in the one mode of its list.
OSErr DMGetDisplayMode(GDHandle theDevice, VDSwitchInfoRec* switchInfo)
{
	DMListType list;
	DMListIndexType count;

	if (!theDevice || !*theDevice || !switchInfo)
		return paramErr;
	if (!TestDeviceAttribute(theDevice, 13))
		return kDMNotFoundErr;
	if (DMNewDisplayModeList(QDGetCGDirectDisplayID(theDevice), 0, 0, &count, &list) != noErr)
		return kDMDisplayNotFoundErr;
	memset(switchInfo, 0, sizeof(*switchInfo));
	switchInfo->csMode = (SInt16) modeOfDepth((short) (*(*theDevice)->gdPMap)->pixelSize);
	switchInfo->csData = count ? ((struct ModeList*) list)->modes[0].resolution.csDisplayModeID : 0;
	switchInfo->csBaseAddr = (*(*theDevice)->gdPMap)->baseAddr;
	DMDisposeList(list);
	return noErr;
}

OSErr DMCheckDisplayMode(GDHandle theDevice, unsigned long mode, unsigned long depthMode, unsigned long* switchFlags, unsigned long reserved,
	Boolean* modeOk)
{
	if (!theDevice || !*theDevice || !modeOk)
		return paramErr;
	if (!TestDeviceAttribute(theDevice, 13))
		return kDMNotFoundErr;
	if (switchFlags)
		*switchFlags = 0;
	// a mode of 0 is the mode the screen is in, a depth mode of 0 the depth it has
	short depth = depthMode ? depthOfMode((UInt32) depthMode) : (short) (*(*theDevice)->gdPMap)->pixelSize;

	*modeOk = (mode == 0 || modeIsCurrent(theDevice, (UInt32) mode)) && depth != 0 && HasDepth(theDevice, depth, 0, 0);
	if (switchFlags) {
		// a mode the screen can be in needs no confirmation by the user (kNoSwitchConfirmBit, bit 0: programs read a mode that has
		// it as usable); a depth the screen does not have in that mode is reported as kDepthNotAvailableBit (bit 1)
		if (*modeOk)
			*switchFlags |= 1 << 0;
		else if (depth != 0)
			*switchFlags |= 1 << 1;
	}
	return noErr;
}

OSErr DMSetDisplayMode(GDHandle theDevice, unsigned long mode, unsigned long* depthMode, unsigned long reserved, Handle displayState)
{
	Boolean ok = false;

	if (!theDevice || !*theDevice)
		return paramErr;
	if (DMCheckDisplayMode(theDevice, mode, depthMode ? *depthMode : 0, NULL, 0, &ok) != noErr || !ok)
		return kDMGenErr;
	if (depthMode && *depthMode) {
		OSErr err = SetDepth(theDevice, depthOfMode((UInt32) *depthMode), 0, 0);

		if (err != noErr)
			return err;
	}
	if (depthMode)
		*depthMode = modeOfDepth((short) (*(*theDevice)->gdPMap)->pixelSize);
	return noErr;
}

// SetDeviceAttribute(gdh, attribute, value): sets or clears an attribute bit of the device (Imaging With QuickDraw, "GDevice Attributes")
void SetDeviceAttribute(GDHandle gdh, short attribute, Boolean value)
{
	if (!gdh || !*gdh || attribute < 0 || attribute > 15)
		return;
	if (value)
		(*gdh)->gdFlags |= (short) (1 << attribute);
	else
		(*gdh)->gdFlags &= (short) ~(1 << attribute);
}

#endif
