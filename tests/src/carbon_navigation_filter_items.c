// Copyright (C) 2026 Lubos Dolezel
//
// What the object filter of NavGetFile is given (32-bit API). For every item of the listing the filter gets a file specification
// and the information record, and what the filter does with a file or a folder in the way programs of the Mac OS 9 style do
// works: a filter that reads the Finder information of the item with FSpGetFInfo and keeps the items that do not have one
// (folders) shows the folders, and the information record is of version 1, with isFolder set for a folder. The specification of a folder
// has its own directory ID as the parent and no name (observed on macOS 10.14.4 i386, vd-upstream/mac-probes/pp598c/nav_filter_folders.c).
// The dialog is cancelled from a timer after the listing has been made. The program needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __LP64__

int main(void)
{
	printf("PASS carbon_navigation_filter_items (no 64-bit API)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static char g_dir[] = "/tmp/carbon_navigation_filter_itemsXXXXXX";
static int g_sawFile, g_sawFolder;
static SInt32 g_folderID;

static pascal Boolean filter(AEDesc* item, void* info, void* userData, NavFilterModes mode)
{
	NavFileOrFolderInfo* i = (NavFileOrFolderInfo*) info;
	FSSpec spec;
	FInfo finder;
	OSErr err;

	CHECK(item->descriptorType == typeFSS);
	CHECK(AEGetDescData(item, &spec, sizeof(spec)) == noErr);
	CHECK(i->version == 1);
	CHECK(mode == kNavFilteringBrowserList);
	err = FSpGetFInfo(&spec, &finder);
	if (i->isFolder) {
		if (spec.name[0] == 0 && spec.parID == g_folderID)
			g_sawFolder = 1;
		// the item has no Finder information: a filter that keeps such items keeps the folder
		CHECK(err != noErr);
	} else if (spec.name[0] == 5 && memcmp(spec.name + 1, "a.txt", 5) == 0) {
		g_sawFile = 1;
		CHECK(err == noErr);
	}
	return err != noErr || !i->isFolder;
}

static void finish(EventLoopTimerRef timer, void* userData)
{
	char path[128];

	CHECK(g_sawFile);
	CHECK(g_sawFolder);
	snprintf(path, sizeof(path), "%s/a.txt", g_dir);
	unlink(path);
	snprintf(path, sizeof(path), "%s/sub", g_dir);
	rmdir(path);
	rmdir(g_dir);
	if (g_failures) {
		printf("FAIL carbon_navigation_filter_items: %d failure(s)\n", g_failures);
		fflush(stdout);
		_exit(1);
	}
	printf("PASS carbon_navigation_filter_items\n");
	fflush(stdout);
	_exit(0);
}

int main(void)
{
	char path[128];
	FSRef ref;
	FSCatalogInfo catalog;
	FSSpec dirSpec;
	AEDesc location;
	NavDialogOptions options;
	NavReplyRecord reply;
	EventLoopTimerRef timer;
	FILE* f;

	alarm(90);
	if (!mkdtemp(g_dir))
		return 1;
	snprintf(path, sizeof(path), "%s/sub", g_dir);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/a.txt", g_dir);
	f = fopen(path, "w");
	fputs("x", f);
	fclose(f);
	if (FSPathMakeRef((const UInt8*) path, &ref, NULL) != noErr)
		return 1;
	snprintf(path, sizeof(path), "%s/sub", g_dir);
	if (FSPathMakeRef((const UInt8*) path, &ref, NULL) != noErr
	    || FSGetCatalogInfo(&ref, kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) != noErr)
		return 1;
	g_folderID = (SInt32) catalog.nodeID;
	if (FSPathMakeRef((const UInt8*) g_dir, &ref, NULL) != noErr
	    || FSGetCatalogInfo(&ref, kFSCatInfoVolume | kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) != noErr)
		return 1;
	{
		Str255 empty = "\0";
		if (FSMakeFSSpec(catalog.volume, (SInt32) catalog.nodeID, empty, &dirSpec) != noErr)
			return 1;
	}
	AECreateDesc(typeFSS, &dirSpec, sizeof(dirSpec), &location);
	NavGetDefaultDialogOptions(&options);
	InstallEventLoopTimer(GetMainEventLoop(), 6.0, 0, NewEventLoopTimerUPP(finish), NULL, &timer);
	NavGetFile(&location, &reply, &options, NULL, NULL, NewNavObjectFilterUPP(filter), NULL, NULL);
	printf("FAIL: the dialog ended before the timer\n");
	return 1;
}
#endif
