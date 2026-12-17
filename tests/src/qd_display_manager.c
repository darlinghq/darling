// Copyright (C) 2026 Lubos Dolezel
//
// The Display Manager's mode calls for the screens of the process (32-bit only): the display ID of a screen device, the list of the display modes
// of a screen and what an entry holds (the resolution is the screen's, the depths are the ones HasDepth gives), the check of a mode and a depth
// mode, the switch to the mode the screen is in, and SetDeviceAttribute. The declarations are those of the Display Manager SDK's Displays.h (the
// Carbon headers of this tree do not have them).
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Display Manager is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#pragma pack(push, 2)
typedef struct { SInt16 csMode; UInt32 csData; UInt16 csPage; void* csBaseAddr; UInt32 csReserved; } VDSwitchInfoRec;
typedef struct { UInt32 csPreviousDisplayModeID, csDisplayModeID, csHorizontalPixels, csVerticalLines; Fixed csRefreshRate; UInt16 csMaxDepthMode;
	UInt32 csResolutionFlags, csReserved[2]; } VDResolutionInfoRec;
typedef struct { SInt32 vpBaseOffset; SInt16 vpRowBytes; Rect vpBounds; SInt16 vpVersion, vpPackType; SInt32 vpPackSize; Fixed vpHRes, vpVRes;
	SInt16 vpPixelType, vpPixelSize, vpCmpCount, vpCmpSize; SInt32 vpPlaneBytes; } VPBlock;
typedef struct { VDSwitchInfoRec* depthSwitchInfo; VPBlock* depthVPBlock; UInt32 depthFlags, depthReserved1, depthReserved2; } DMDepthInfoRec;
typedef struct { UInt32 depthBlockCount; DMDepthInfoRec* depthVPBlock; UInt32 depthBlockFlags, depthBlockReserved1, depthBlockReserved2; } DMDepthInfoBlockRec;
typedef struct {
	UInt32 displayModeFlags;
	VDSwitchInfoRec* displayModeSwitchInfo;
	VDResolutionInfoRec* displayModeResolutionInfo;
	void* displayModeTimingInfo;
	DMDepthInfoBlockRec* displayModeDepthBlockInfo;
	UInt32 displayModeVersion;
	unsigned char* displayModeName;
	void* displayModeDisplayInfo;
} DMDisplayModeListEntryRec;
#pragma pack(pop)

typedef void (*IteratorProc)(void* userData, unsigned long itemIndex, DMDisplayModeListEntryRec* entry);

OSErr DMGetDisplayIDByGDevice(GDHandle displayDevice, unsigned long* displayID, Boolean failToMain);
OSErr DMNewDisplayModeList(unsigned long displayID, unsigned long modeListFlags, unsigned long reserved, unsigned long* count, void** list);
OSErr DMGetIndexedDisplayModeFromList(void* list, unsigned long itemIndex, unsigned long reserved, IteratorProc iterator, void* userData);
OSErr DMDisposeList(void* list);
OSErr DMCheckDisplayMode(GDHandle device, unsigned long mode, unsigned long depthMode, unsigned long* switchFlags, unsigned long reserved, Boolean* modeOk);
OSErr DMGetDisplayMode(GDHandle device, VDSwitchInfoRec* switchInfo);
OSErr DMGetGDeviceByDisplayID(unsigned long displayID, GDHandle* device, Boolean failToMain);
OSErr DMBeginConfigureDisplays(Handle* displayState);
OSErr DMEndConfigureDisplays(Handle displayState);
OSErr DMSetDisplayMode(GDHandle device, unsigned long mode, unsigned long* depthMode, unsigned long reserved, Handle displayState);
void SetDeviceAttribute(GDHandle gdh, short attribute, Boolean value);

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

struct seen { unsigned depthsChecked, depthsBad, maxPixelSize; unsigned count; unsigned long index; unsigned width, height; unsigned long id, depthModes; unsigned char name[32]; };

static void iterator(void* userData, unsigned long itemIndex, DMDisplayModeListEntryRec* entry)
{
	struct seen* s = userData;

	s->count++;
	s->index = itemIndex;
	s->width = entry->displayModeResolutionInfo->csHorizontalPixels;
	s->height = entry->displayModeResolutionInfo->csVerticalLines;
	s->id = entry->displayModeResolutionInfo->csDisplayModeID;
	s->depthModes = entry->displayModeDepthBlockInfo->depthBlockCount;
	// each depth of the mode: the parameters block has the size of the mode and the pixel format of the depth (programs pick their
	// screen mode from these) and the switch info is that of the depth mode and of the mode
	for (UInt32 i = 0; i < s->depthModes; i++) {
		DMDepthInfoRec* d = &entry->displayModeDepthBlockInfo->depthVPBlock[i];
		VPBlock* vp = d->depthVPBlock;

		s->depthsChecked++;
		if (!vp || !d->depthSwitchInfo || vp->vpBounds.right - vp->vpBounds.left != (short) s->width ||
			vp->vpBounds.bottom - vp->vpBounds.top != (short) s->height || vp->vpPixelSize < 1 || vp->vpPixelSize > 32 ||
			d->depthSwitchInfo->csData != s->id || vp->vpRowBytes < (short) (s->width * vp->vpPixelSize / 8) ||
			(vp->vpPixelType == 16) != (vp->vpPixelSize > 8))
			s->depthsBad++;
		else if ((unsigned) vp->vpPixelSize > s->maxPixelSize)
			s->maxPixelSize = (unsigned) vp->vpPixelSize;
	}
	memcpy(s->name, entry->displayModeName, 1 + entry->displayModeName[0]);
}

int main(void)
{
	GDHandle main = GetMainDevice();
	unsigned long id = 0, count = 0, flags = 0xFF, depthMode;
	void* list = NULL;
	Boolean ok;
	struct seen seen = { 0 };
	short savedFlags;

	setbuf(stdout, NULL);
	CHECK(DMGetDisplayIDByGDevice(main, &id, false) == noErr && id != 0);
	// a device that is no screen has no display; the main display answers for it when asked to
	{
		GDHandle none = (GDHandle) NewHandleClear(sizeof(GDevice));
		unsigned long other = 0;

		CHECK(none && DMGetDisplayIDByGDevice(none, &other, false) == kDMDisplayNotFoundErr && other == 0);
		CHECK(none && DMGetDisplayIDByGDevice(none, &other, true) == noErr && other == id);
	}
	CHECK(DMNewDisplayModeList(id, 0, 0, &count, &list) == noErr && count >= 1 && list != NULL);
	CHECK(DMGetIndexedDisplayModeFromList(list, 0, 0, iterator, &seen) == noErr);
	CHECK(seen.count == 1 && seen.index == 0);
	CHECK(seen.width == (unsigned) ((*main)->gdRect.right - (*main)->gdRect.left) && seen.height == (unsigned) ((*main)->gdRect.bottom - (*main)->gdRect.top));
	CHECK(seen.id != 0 && seen.depthModes >= 1 && seen.name[0] > 0);
	CHECK(seen.depthsChecked == seen.depthModes && seen.depthsBad == 0 && seen.maxPixelSize >= 16);
	CHECK(DMGetIndexedDisplayModeFromList(list, count, 0, iterator, &seen) == kDMNotFoundErr);
	CHECK(DMGetIndexedDisplayModeFromList(NULL, 0, 0, iterator, &seen) == paramErr);

	// the mode the screen is in, and the depth it has, are fine; a mode that is not in the list is not
	CHECK(DMCheckDisplayMode(main, seen.id, 0, &flags, 0, &ok) == noErr && ok && flags == 1);   // kNoSwitchConfirmBit: no confirmation needed
	CHECK(DMCheckDisplayMode(main, 0, 0, &flags, 0, &ok) == noErr && ok);
	CHECK(DMCheckDisplayMode(main, seen.id + 100, 0, &flags, 0, &ok) == noErr && !ok && (flags & 1) == 0);
	CHECK(DMCheckDisplayMode(NULL, 0, 0, &flags, 0, &ok) == paramErr);

	// the mode the screen is in: its depth mode, the ID of the mode in the list and the base address of the pixels
	{
		VDSwitchInfoRec info;

		memset(&info, 0xEE, sizeof info);
		CHECK(DMGetDisplayMode(main, &info) == noErr);
		CHECK(info.csMode >= 128 && info.csMode < 134 && info.csData == seen.id && info.csPage == 0);
		CHECK(info.csBaseAddr == (*(*main)->gdPMap)->baseAddr);
		CHECK(DMGetDisplayMode(NULL, &info) == paramErr && DMGetDisplayMode(main, NULL) == paramErr);
	}

	// the device of a display, the main one for a display that has none when asked to, and the bracket of a reconfiguration
	{
		GDHandle device = NULL;
		Handle state = NULL;

		CHECK(DMGetGDeviceByDisplayID(id, &device, false) == noErr && device == main);
		CHECK(DMGetGDeviceByDisplayID(0x7FFFFFF1, &device, false) == kDMDisplayNotFoundErr && device == NULL);
		CHECK(DMGetGDeviceByDisplayID(0x7FFFFFF1, &device, true) == noErr && device == main);
		CHECK(DMGetGDeviceByDisplayID(id, NULL, false) == paramErr);
		CHECK(DMBeginConfigureDisplays(&state) == noErr && state != NULL && DMEndConfigureDisplays(state) == noErr);
		CHECK(DMBeginConfigureDisplays(NULL) == paramErr && DMEndConfigureDisplays(NULL) == noErr);
	}

	depthMode = 0;
	CHECK(DMSetDisplayMode(main, seen.id, &depthMode, 0, NULL) == noErr && depthMode >= 128 && depthMode < 134);
	CHECK(DMSetDisplayMode(main, seen.id + 100, &depthMode, 0, NULL) == kDMGenErr);

	// SetDeviceAttribute sets and clears a bit that TestDeviceAttribute reads
	savedFlags = (*main)->gdFlags;
	SetDeviceAttribute(main, 3, true);
	CHECK(TestDeviceAttribute(main, 3));
	SetDeviceAttribute(main, 3, false);
	CHECK(!TestDeviceAttribute(main, 3));
	(*main)->gdFlags = savedFlags;

	CHECK(DMDisposeList(list) == noErr);
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
#endif
