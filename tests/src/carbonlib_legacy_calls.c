// Copyright (C) 2026 Lubos Dolezel
//
// CarbonLib calls that 32-bit Carbon still has (Mojave 10.14.4 i386 exports them): InitContextualMenus and
// ProcessIsContextualMenuClient (Menu Manager Reference), FMGetGeneration (Font Manager Reference), TECGetInfo (Text
// Encoding Conversion Manager Reference) and SetScrapPromiseKeeper (Scrap Manager Reference), SetCurrentA5 and SetA5 (OSUtils.h),
// PMSelectorCount (Power.h), OpenRFPerm (Resources.h) and QDGetPictureBounds (QuickDraw). The values checked were
// observed black-box on Mojave 10.14.4 i386; the promise keeper part follows the Scrap Manager Reference.
//
// Build for i386 and run with `darling shell`.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (these calls are 32-bit only)\n");
	return 0;
}
#else
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(cond) do { if (cond) printf("PASS line %d\n", __LINE__); else { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static int keeperCalls;
static ScrapFlavorType keeperType;
static void* keeperData;

// keeps the promise of 'TEXT' with "kept"
static OSStatus keeper(ScrapRef scrap, ScrapFlavorType type, void* userData)
{
	keeperCalls++;
	keeperType = type;
	keeperData = userData;
	return PutScrapFlavor(scrap, type, kScrapFlavorMaskNone, 4, "kept");
}

int main(void)
{
	ProcessSerialNumber me = { 0, kCurrentProcess };

	// a process is a contextual menu client once it called InitContextualMenus
	CHECK(!ProcessIsContextualMenuClient(&me));
	CHECK(InitContextualMenus() == noErr);
	CHECK(ProcessIsContextualMenuClient(&me));

	// no font changed in this process
	CHECK(FMGetGeneration() == 0);

	TECInfoHandle info = NULL;
	CHECK(TECGetInfo(&info) == noErr && info && *info);
	if (info && *info)
	{
		CHECK(GetHandleSize((Handle) info) == 84 && sizeof(TECInfo) == 84);
		CHECK((*info)->format == kTECInfoCurrentFormat && kTECInfoCurrentFormat == 2);
		CHECK((*info)->tecVersion == 0x0500 && (*info)->tecUnicodeConverterFeatures == 0xFF);
		CHECK((*info)->tecTextConverterFeatures == 0 && (*info)->tecTextCommonFeatures == 0);
		CHECK((*info)->tecLowestTEFileVersion == 0x0500 && (*info)->tecHighestTEFileVersion == 0x0500);
		DisposeHandle((Handle) info);
	}

	// a promised flavor is kept by the scrap's promise keeper when its data is asked for
	ScrapRef scrap = NULL;
	char buffer[16] = { 0 };
	Size size = sizeof(buffer);
	int data = 7;

	CHECK(ClearCurrentScrap() == noErr && GetCurrentScrap(&scrap) == noErr && scrap);
	CHECK(SetScrapPromiseKeeper(scrap, NewScrapPromiseKeeperUPP(keeper), &data) == noErr);
	CHECK(SetScrapPromiseKeeper(NULL, NULL, NULL) == badScrapRefErr);
	CHECK(PutScrapFlavor(scrap, 'TEXT', kScrapFlavorMaskNone, kScrapFlavorSizeUnknown, NULL) == noErr);
	CHECK(keeperCalls == 0);
	CHECK(GetScrapFlavorData(scrap, 'TEXT', &size, buffer) == noErr && size == 4 && !memcmp(buffer, "kept", 4));
	CHECK(keeperCalls == 1 && keeperType == 'TEXT' && keeperData == &data);
	// a flavor that has its data cannot be put again
	CHECK(PutScrapFlavor(scrap, 'TEXT', kScrapFlavorMaskNone, 4, "more") == duplicateScrapFlavorErr);

	// with no keeper a promise is not kept
	CHECK(ClearCurrentScrap() == noErr && GetCurrentScrap(&scrap) == noErr);
	CHECK(SetScrapPromiseKeeper(scrap, NULL, NULL) == noErr);
	CHECK(PutScrapFlavor(scrap, 'PICT', kScrapFlavorMaskNone, kScrapFlavorSizeUnknown, NULL) == noErr);
	size = sizeof(buffer);
	CHECK(GetScrapFlavorData(scrap, 'PICT', &size, buffer) != noErr);

	// native code has no A5 world
	CHECK(SetCurrentA5() == 0);
	CHECK(SetA5(5) == 0 && SetA5(7) == 0 && SetCurrentA5() == 0);
	CHECK(PMSelectorCount() == 0);

	// the frame of a picture is big-endian in the picture, and in the program's byte order in the answer
	static const unsigned char picture[] = { 0, 10, 0, 1, 0, 2, 0, 30, 0xFF, 0xF0 };
	Handle bytes = NewHandle(sizeof(picture));
	Rect bounds = { 9, 9, 9, 9 };
	memcpy(*bytes, picture, sizeof(picture));
	CHECK(QDGetPictureBounds((PicHandle) bytes, &bounds) == &bounds);
	CHECK(bounds.top == 1 && bounds.left == 2 && bounds.bottom == 30 && bounds.right == -16);
	DisposeHandle(bytes);

	Rect frame = { 10, 20, 110, 220 };
	GWorldPtr world = NULL;
	CHECK(NewGWorld(&world, 32, &frame, NULL, NULL, 0) == noErr);
	SetGWorld(world, NULL);
	PicHandle recorded = OpenPicture(&frame);
	ClosePicture();
	CHECK(recorded && QDGetPictureBounds(recorded, &bounds) == &bounds && EqualRect(&bounds, &frame));
	PictInfo pictInfo;
	CHECK(GetPictInfo(recorded, &pictInfo, 0, 0, 0, 0) == noErr && EqualRect(&pictInfo.sourceRect, &frame));
	KillPicture(recorded);

	// OpenRFPerm: a name in the default directory
	FSRef folder, made;
	FSSpec spec;
	char path[] = "/tmp/openrfpermXXXXXX", file[64];
	CHECK(mkdtemp(path) != NULL);
	snprintf(file, sizeof(file), "%s/rsrc", path);
	CHECK(OpenRFPerm((const unsigned char*) "\x09not there", 0, fsRdPerm) == -1 && ResError() == fnfErr);
	CHECK(FSPathMakeRef((const UInt8*) path, &folder, NULL) == noErr);
	static const UniChar name[] = { 'r', 's', 'r', 'c' };
	FSCreateResFile(&folder, 4, name, 0, NULL, &made, &spec);
	CHECK(ResError() == noErr);
	CHECK(HSetVol(NULL, spec.vRefNum, spec.parID) == noErr);
	short refNum = OpenRFPerm(spec.name, 0, fsRdPerm);
	CHECK(refNum != -1 && ResError() == noErr && CurResFile() == refNum);
	CloseResFile(refNum);
	// FSOpenResourceFile makes the file current as well
	HFSUniStr255 resourceFork;
	const ResFileRefNum before = CurResFile();
	CHECK(FSGetResourceForkName(&resourceFork) == noErr);
	CHECK(FSOpenResourceFile(&made, resourceFork.length, resourceFork.unicode, fsRdPerm, &refNum) == noErr);
	CHECK(refNum != before && CurResFile() == refNum && Count1Types() == 0);
	CloseResFile(refNum);
	unlink(file);
	rmdir(path);

	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
#endif
