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
//
// The rest of the Display Manager is here too: the bracket of a reconfiguration (with its state handle), the notification procedures, the calls
// that move, mirror, add or remove displays (which answer for screens that are the host's displays and that a program cannot change) and the lists
// of display components (there are none). Function list and signatures: the Display Manager Reference (Carbon), and Displays.h of the Universal
// Interfaces as published with QuickTime for Windows.
#ifndef __LP64__

#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CoreGraphics/CGDirectDisplay.h>
#include <QD/QD.h>
#include <pthread.h>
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

// ---------------------------------------------------------------- configuration state and notification

enum {
	kDMNotifyInstalled = 1, kDMNotifyEvent = 2, kDMNotifyPrep = 4, kDMNotifyDependents = 6, kDMNotifySuspendConfigure = 7,
	kDMNotifyResumeConfigure = 8,
	kMaxNotifyProcs = 16, kMaxConfigureStates = 8
};

typedef struct { UInt32 descriptorType; void* dataHandle; } DMEventDesc;   // an AEDesc
typedef void (*DMNotificationProcPtr)(DMEventDesc* theEvent);
typedef void (*DMExtendedNotificationProcPtr)(void* userData, short theMessage, void* notifyData);
typedef struct { UInt32 notifyType, notifyClass, notifyPortID; void* notifyComponent; UInt32 notifyVersion, notifyFlags, notifyReserved,
	notifyFuture; } DependentNotifyRec;

static pthread_mutex_t gConfigLock = PTHREAD_MUTEX_INITIALIZER;
static struct notifyProc { void* proc; void* userData; Boolean extended; } gProcs[kMaxNotifyProcs];
static Handle gStates[kMaxConfigureStates];
static unsigned gStateCount, gSuspendCount;
static Boolean gChangePending;

static void callExtended(void* proc, void* userData, short message, void* data)
{
	_MixedModeCallableProc((DMExtendedNotificationProcPtr) proc)(userData, message, data);
}

// Sends a message to the procedures registered: the extended ones get every message, the others only kDMNotifyEvent (the Display Notice
// event). The list is copied first, as a procedure may register or remove one.
static void notify(short message, void* data)
{
	struct notifyProc procs[kMaxNotifyProcs];
	DMEventDesc event = { 'null', NULL };

	pthread_mutex_lock(&gConfigLock);
	memcpy(procs, gProcs, sizeof(procs));
	pthread_mutex_unlock(&gConfigLock);
	if (message == kDMNotifyEvent)
		data = &event;
	for (int i = 0; i < kMaxNotifyProcs; i++) {
		if (!procs[i].proc)
			continue;
		if (procs[i].extended)
			callExtended(procs[i].proc, procs[i].userData, message, data);
		else if (message == kDMNotifyEvent)
			_MixedModeCallableProc((DMNotificationProcPtr) procs[i].proc)(&event);
	}
}

// A change of the screens: told at once, or when the outermost bracket ends.
static void screensChanged(void)
{
	pthread_mutex_lock(&gConfigLock);
	Boolean bracketed = gStateCount != 0;

	if (bracketed)
		gChangePending = true;
	pthread_mutex_unlock(&gConfigLock);
	if (!bracketed) {
		notify(kDMNotifyPrep, NULL);
		notify(kDMNotifyEvent, NULL);
	}
}

// A state argument is NULL (the program did not bracket the change) or a handle that DMBeginConfigureDisplays gave.
static Boolean validState(Handle state)
{
	Boolean found = state == NULL;

	pthread_mutex_lock(&gConfigLock);
	for (unsigned i = 0; i < gStateCount && !found; i++)
		found = gStates[i] == state;
	pthread_mutex_unlock(&gConfigLock);
	return found;
}

static OSErr addProc(void* proc, void* userData, Boolean extended)
{
	OSErr err = memFullErr;

	if (!proc)
		return paramErr;
	pthread_mutex_lock(&gConfigLock);
	for (int i = 0; i < kMaxNotifyProcs && err != noErr; i++)
		if (gProcs[i].proc == proc && gProcs[i].userData == userData && gProcs[i].extended == extended)
			err = noErr;
	for (int i = 0; i < kMaxNotifyProcs && err != noErr; i++)
		if (!gProcs[i].proc) {
			gProcs[i] = (struct notifyProc) { proc, userData, extended };
			err = noErr;
		}
	pthread_mutex_unlock(&gConfigLock);
	return err;
}

static OSErr removeProc(void* proc, void* userData, Boolean extended)
{
	OSErr err = kDMNotFoundErr;

	if (!proc)
		return paramErr;
	pthread_mutex_lock(&gConfigLock);
	for (int i = 0; i < kMaxNotifyProcs; i++)
		if (gProcs[i].proc == proc && gProcs[i].userData == userData && gProcs[i].extended == extended) {
			gProcs[i] = (struct notifyProc) { NULL, NULL, false };
			err = noErr;
		}
	pthread_mutex_unlock(&gConfigLock);
	return err;
}

OSErr DMRegisterNotifyProc(void* notificationProc, void* whichPSN)
{
	return addProc(notificationProc, NULL, false);
}

OSErr DMRemoveNotifyProc(void* notificationProc, void* whichPSN)
{
	return removeProc(notificationProc, NULL, false);
}

OSErr DMRegisterExtendedNotifyProc(void* notifyProc, void* notifyUserData, unsigned short notifyOnFlags, void* whichPSN)
{
	OSErr err = addProc(notifyProc, notifyUserData, true);

	if (err == noErr)
		callExtended(notifyProc, notifyUserData, kDMNotifyInstalled, NULL);
	return err;
}

OSErr DMRemoveExtendedNotifyProc(void* notifyProc, void* notifyUserData, void* whichPSN, unsigned short removeFlags)
{
	return removeProc(notifyProc, notifyUserData, true);
}

OSErr DMSendDependentNotification(UInt32 notifyType, UInt32 notifyClass, DisplayIDType displayID, void* notifyComponent)
{
	DependentNotifyRec record = { notifyType, notifyClass, displayID, notifyComponent, 0, 0, 0, 0 };

	notify(kDMNotifyDependents, &record);
	return noErr;
}

// DMBeginConfigureDisplays(state) and DMEndConfigureDisplays(state): the bracket of a change of the screens (the state handle of the
// calls in between). Notification of the changes waits for the end of the outermost bracket.
OSErr DMBeginConfigureDisplays(Handle* displayState)
{
	if (!displayState)
		return paramErr;
	*displayState = NewHandleClear(sizeof(UInt32));
	if (!*displayState)
		return memFullErr;
	pthread_mutex_lock(&gConfigLock);
	Boolean room = gStateCount < kMaxConfigureStates, outermost = gStateCount == 0;

	if (room)
		gStates[gStateCount++] = *displayState;
	pthread_mutex_unlock(&gConfigLock);
	if (!room) {
		DisposeHandle(*displayState);
		*displayState = NULL;
		return memFullErr;
	}
	if (outermost)
		notify(kDMNotifyPrep, NULL);
	return noErr;
}

OSErr DMEndConfigureDisplays(Handle displayState)
{
	Boolean found = false, tell = false;

	if (!displayState)
		return noErr;
	pthread_mutex_lock(&gConfigLock);
	for (unsigned i = 0; i < gStateCount && !found; i++)
		if (gStates[i] == displayState) {
			memmove(&gStates[i], &gStates[i + 1], (gStateCount - i - 1) * sizeof(gStates[0]));
			gStateCount--;
			found = true;
		}
	if (found && gStateCount == 0) {
		tell = gChangePending;
		gChangePending = false;
		gSuspendCount = 0;
	}
	pthread_mutex_unlock(&gConfigLock);
	if (!found)
		return paramErr;
	DisposeHandle(displayState);
	if (tell)
		notify(kDMNotifyEvent, NULL);
	return noErr;
}

// DMSuspendConfigure(state, reserved) and DMResumeConfigure(state, reserved) are not in Carbon: LaunchCFMApp answers PEF programs' imports of
// them through this entry point. The extended notification procedures are told of each.
OSErr _DMConfigureSuspension(Handle displayState, Boolean resume)
{
	Boolean tell;

	if (!validState(displayState))
		return paramErr;
	pthread_mutex_lock(&gConfigLock);
	tell = !resume || gSuspendCount != 0;
	if (!resume)
		gSuspendCount++;
	else if (gSuspendCount != 0)
		gSuspendCount--;
	pthread_mutex_unlock(&gConfigLock);
	if (tell)
		notify(resume ? kDMNotifyResumeConfigure : kDMNotifySuspendConfigure, NULL);
	return noErr;
}

// The universal procedure pointer of an iterator is the procedure itself, as for the other callbacks of this system
DMDisplayModeListIteratorUPP NewDMDisplayModeListIteratorUPP(DMDisplayModeListIteratorProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeDMDisplayModeListIteratorUPP(DMDisplayModeListIteratorUPP userUPP)
{
}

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
	if (!validState(displayState))
		return paramErr;
	if (DMCheckDisplayMode(theDevice, mode, depthMode ? *depthMode : 0, NULL, 0, &ok) != noErr || !ok)
		return kDMGenErr;
	short before = (short) (*(*theDevice)->gdPMap)->pixelSize;
	if (depthMode && *depthMode) {
		OSErr err = SetDepth(theDevice, depthOfMode((UInt32) *depthMode), 0, 0);

		if (err != noErr)
			return err;
	}
	if (depthMode)
		*depthMode = modeOfDepth((short) (*(*theDevice)->gdPMap)->pixelSize);
	if ((*(*theDevice)->gdPMap)->pixelSize != before)
		screensChanged();
	return noErr;
}

// ---------------------------------------------------------------- displays and their arrangement

static unsigned screenCount(void)
{
	unsigned n = 0;

	for (GDHandle d = DMGetFirstScreenDevice(false); d; d = DMGetNextScreenDevice(d, false))
		n++;
	return n;
}

// The result for a device argument that has to be a screen: noErr, or why not
static OSErr screenArgument(GDHandle device, Handle displayState)
{
	if (!device || !*device || !validState(displayState))
		return paramErr;
	return TestDeviceAttribute(device, 13) ? noErr : kDMNotFoundErr;
}

// The screens are the host's displays, which have no video driver that a program could give to the Display Manager.
OSErr DMAddDisplay(GDHandle newDevice, short driver, UInt32 mode, UInt32 reserved, UInt32 displayID, void* displayComponent, Handle displayState)
{
	return !newDevice || !validState(displayState) ? paramErr : kDMDriverNotDisplayMgrAwareErr;
}

OSErr DMNewDisplay(GDHandle* newDevice, short driverRefNum, UInt32 mode, UInt32 reserved, DisplayIDType displayID, void* displayComponent,
	Handle displayState)
{
	if (!newDevice || !validState(displayState))
		return paramErr;
	*newDevice = NULL;
	return kDMDriverNotDisplayMgrAwareErr;
}

OSErr DMDisposeDisplay(GDHandle disposeDevice, Handle displayState)
{
	OSErr err = screenArgument(disposeDevice, displayState);

	return err != noErr ? err : kDMGenErr;
}

OSErr DMRemoveDisplay(GDHandle removeDevice, Handle displayState)
{
	OSErr err = screenArgument(removeDevice, displayState);

	return err != noErr ? err : kDMGenErr;
}

// The last display cannot be disabled: asking to leaves it enabled.
OSErr DMDisableDisplay(GDHandle disableDevice, Handle displayState)
{
	OSErr err = screenArgument(disableDevice, displayState);

	return err != noErr ? err : screenCount() == 1 ? noErr : kDMGenErr;
}

OSErr DMEnableDisplay(GDHandle enableDevice, Handle displayState)
{
	return screenArgument(enableDevice, displayState);
}

// A move to where the screen already is succeeds; the main screen cannot move; the others are where the host has them.
OSErr DMMoveDisplay(GDHandle moveDevice, short x, short y, Handle displayState)
{
	OSErr err = screenArgument(moveDevice, displayState);

	if (err != noErr)
		return err;
	if ((*moveDevice)->gdRect.left == x && (*moveDevice)->gdRect.top == y)
		return noErr;
	return TestDeviceAttribute(moveDevice, 11) ? kDMMainDisplayCannotMoveErr : kDMGenErr;
}

OSErr DMSetMainDisplay(GDHandle newMainDevice, Handle displayState)
{
	OSErr err = screenArgument(newMainDevice, displayState);

	return err != noErr ? err : TestDeviceAttribute(newMainDevice, 11) ? noErr : kDMGenErr;
}

// The region of the desktop: the union of the screens. It is kept, and owned by the Display Manager.
OSErr DMGetDeskRegion(RgnHandle* desktopRegion)
{
	static RgnHandle desk;

	if (!desktopRegion)
		return paramErr;
	if (!desk && !(desk = NewRgn()))
		return memFullErr;
	RgnHandle part = NewRgn();

	if (!part)
		return memFullErr;
	SetEmptyRgn(desk);
	for (GDHandle d = DMGetFirstScreenDevice(false); d; d = DMGetNextScreenDevice(d, false)) {
		RectRgn(part, &(*d)->gdRect);
		UnionRgn(desk, part, desk);
	}
	DisposeRgn(part);
	*desktopRegion = desk;
	return noErr;
}

// The desktop behind the windows is drawn by the host's window system.
void DMDrawDesktopRect(Rect* globalRect)
{
}

void DMDrawDesktopRegion(RgnHandle globalRgn)
{
}

// ---------------------------------------------------------------- mirroring (the screens cannot mirror one another)

static Boolean gMirroringBlocked;

static OSErr answer(Boolean* result)
{
	if (!result)
		return paramErr;
	*result = false;
	return noErr;
}

OSErr DMQDIsMirroringCapable(Boolean* qdIsMirroringCapable) { return answer(qdIsMirroringCapable); }
OSErr DMCanMirrorNow(Boolean* canMirrorNow) { return answer(canMirrorNow); }
OSErr DMIsMirroringOn(Boolean* isMirroringOn) { return answer(isMirroringOn); }

OSErr DMMirrorDevices(GDHandle gD1, GDHandle gD2, Handle displayState)
{
	OSErr err = screenArgument(gD1, displayState);

	if (err == noErr)
		err = screenArgument(gD2, displayState);
	if (err != noErr)
		return err;
	if (screenCount() != 2 || gD1 == gD2)
		return kDMWrongNumberOfDisplays;
	return gMirroringBlocked ? kDMMirroringBlocked : kDMGenErr;
}

OSErr DMUnmirrorDevice(GDHandle gDevice, Handle displayState)
{
	OSErr err = screenArgument(gDevice, displayState);

	return err != noErr ? err : kDMMirroringNotOn;
}

OSErr DMGetNextMirroredDevice(GDHandle gDevice, GDHandle* mirroredDevice)
{
	if (!mirroredDevice)
		return paramErr;
	*mirroredDevice = NULL;
	OSErr err = screenArgument(gDevice, NULL);

	return err != noErr ? err : kDMMirroringNotOn;
}

OSErr DMBlockMirroring(void)
{
	gMirroringBlocked = true;
	return noErr;
}

OSErr DMUnblockMirroring(void)
{
	gMirroringBlocked = false;
	return noErr;
}

// ---------------------------------------------------------------- names, preferences, components (there are no display components)

// DMGetNameByAVID: an AVID is a display ID. A number is shown with more than one display, or when forced.
OSErr DMGetNameByAVID(DisplayIDType theID, UInt32 nameFlags, unsigned char* name)
{
	if (!name)
		return paramErr;
	name[0] = 0;
	unsigned number = 0, i = 0;

	for (GDHandle d = DMGetFirstScreenDevice(false); d; d = DMGetNextScreenDevice(d, false)) {
		i++;
		if (QDGetCGDirectDisplayID(d) == theID)
			number = i;
	}
	if (!number)
		return kDMDisplayNotFoundErr;
	Boolean showName = !(nameFlags & (1 << 2)), showNumber = !(nameFlags & (1 << 0)) && (screenCount() > 1 || (nameFlags & (1 << 1)));
	char text[32] = "";

	if (showName && showNumber)
		snprintf(text, sizeof(text), "Display %u", number);
	else if (showName)
		snprintf(text, sizeof(text), "Display");
	else if (showNumber)
		snprintf(text, sizeof(text), "%u", number);
	name[0] = (unsigned char) strlen(text);
	memcpy(name + 1, text, name[0]);
	return noErr;
}

OSErr DMSaveScreenPrefs(UInt32 reserved1, UInt32 saveFlags, UInt32 reserved2)
{
	return noErr;
}

// There is no dialog that asks the user to confirm a configuration: it is taken as confirmed.
OSErr DMConfirmConfiguration(void* filterProc, UInt32 confirmFlags, UInt32 reserved, Handle displayState)
{
	return validState(displayState) ? noErr : paramErr;
}

OSErr DMGetDisplayComponent(GDHandle theDevice, void** displayComponent)
{
	if (!displayComponent)
		return paramErr;
	*displayComponent = NULL;
	OSErr err = screenArgument(theDevice, NULL);

	return err != noErr ? err : kDMNotFoundErr;
}

OSErr DMSetDisplayComponent(GDHandle theDevice, void* displayComponent)
{
	OSErr err = screenArgument(theDevice, NULL);

	return err != noErr ? err : kDMNotFoundErr;
}

OSErr DMResolveDisplayComponents(void)
{
	return noErr;
}

OSErr DMDisposeAVComponent(void* theAVComponent)
{
	return noErr;
}

// A list with no entries, which DMDisposeList frees
static OSErr emptyList(DMListIndexType* count, DMListType* list)
{
	if (!count || !list)
		return paramErr;
	*count = 0;
	*list = calloc(1, sizeof(struct ModeList));
	return *list ? noErr : memFullErr;
}

OSErr DMNewAVDeviceList(UInt32 deviceType, UInt32 deviceListFlags, UInt32 reserved, DMListIndexType* deviceCount, DMListType* deviceList)
{
	return emptyList(deviceCount, deviceList);
}

OSErr DMNewAVEngineList(DisplayIDType displayID, UInt32 engineType, UInt32 minimumFidelity, UInt32 engineListFlags, UInt32 reserved,
	DMListIndexType* engineCount, DMListType* engineList)
{
	return deviceOfDisplay(displayID) ? emptyList(engineCount, engineList) : kDMDisplayNotFoundErr;
}

OSErr DMNewAVPanelList(DisplayIDType displayID, UInt32 panelType, UInt32 minimumFidelity, UInt32 panelListFlags, UInt32 reserved,
	DMListIndexType* panelCount, DMListType* panelList)
{
	return deviceOfDisplay(displayID) ? emptyList(panelCount, panelList) : kDMDisplayNotFoundErr;
}

OSErr DMNewAVPortListByPortType(UInt32 subType, UInt32 portListFlags, UInt32 reserved, DMListIndexType* portCount, DMListType* portList)
{
	return emptyList(portCount, portList);
}

OSErr DMNewAVPortListByDeviceAVID(DisplayIDType theID, UInt32 minimumFidelity, UInt32 portListFlags, UInt32 reserved,
	DMListIndexType* portCount, DMListType* portList)
{
	return deviceOfDisplay(theID) ? emptyList(portCount, portList) : kDMDisplayNotFoundErr;
}

OSErr DMGetIndexedComponentFromList(DMListType panelList, DMListIndexType itemIndex, UInt32 reserved, void* listIterator, void* userData)
{
	return !panelList || !listIterator ? paramErr : kDMNotFoundErr;
}

OSErr DMNewAVIDByPortComponent(void* thePortComponent, UInt32 portKind, UInt32 reserved, DisplayIDType* newID)
{
	if (!newID)
		return paramErr;
	*newID = 0;
	return kDMNotFoundErr;
}

OSErr DMNewAVIDByDeviceComponent(void* theDeviceComponent, UInt32 portKind, UInt32 reserved, DisplayIDType* newID)
{
	return DMNewAVIDByPortComponent(theDeviceComponent, portKind, reserved, newID);
}

OSErr DMGetPortComponentByAVID(DisplayIDType thePortID, void** thePortComponent, void* theDescription, UInt32* thePortKind)
{
	if (thePortComponent)
		*thePortComponent = NULL;
	if (thePortKind)
		*thePortKind = 0;
	return kDMNotFoundErr;
}

OSErr DMGetDeviceComponentByAVID(DisplayIDType theDeviceID, void** theDeviceComponent, void* theDescription, UInt32* theDeviceKind)
{
	return DMGetPortComponentByAVID(theDeviceID, theDeviceComponent, theDescription, theDeviceKind);
}

OSErr DMGetDeviceAVIDByPortAVID(DisplayIDType portAVID, DisplayIDType* deviceAVID)
{
	if (!deviceAVID)
		return paramErr;
	Boolean known = deviceOfDisplay(portAVID) != NULL;

	*deviceAVID = known ? portAVID : 0;
	return known ? noErr : kDMDisplayNotFoundErr;
}

OSErr DMGetEnableByAVID(DisplayIDType theAVID, Boolean* isAVIDEnabledNow, Boolean* canChangeEnableNow)
{
	if (!isAVIDEnabledNow || !canChangeEnableNow)
		return paramErr;
	Boolean known = deviceOfDisplay(theAVID) != NULL;

	*isAVIDEnabledNow = known;
	*canChangeEnableNow = false;
	return known ? noErr : kDMDisplayNotFoundErr;
}

OSErr DMSetEnableByAVID(DisplayIDType theAVID, Boolean doEnable, Handle displayState)
{
	if (!validState(displayState))
		return paramErr;
	if (!deviceOfDisplay(theAVID))
		return kDMDisplayNotFoundErr;
	return doEnable ? noErr : kDMGenErr;
}

OSErr DMGetGraphicInfoByAVID(DisplayIDType theID, void** theAVPict, Handle* theAVIconSuite, void* theAVLocation)
{
	if (theAVPict)
		*theAVPict = NULL;
	if (theAVIconSuite)
		*theAVIconSuite = NULL;
	return kDMNotFoundErr;
}

OSErr DMGetAVPowerState(DisplayIDType theID, void* getPowerState, UInt32 reserved1)
{
	return kDMNotFoundErr;
}

OSErr DMSetAVPowerState(DisplayIDType theID, void* setPowerState, UInt32 powerFlags, Handle displayState)
{
	return validState(displayState) ? kDMNotFoundErr : paramErr;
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
