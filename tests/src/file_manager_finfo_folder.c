// Copyright (C) 2026 Lubos Dolezel
//
// The Finder information calls on a folder (32-bit API). On macOS 10.14.4 FSpGetFInfo, HGetFInfo and PBHGetFInfoSync
// answer fnfErr for an existing folder (a folder is not a file), and give the information of a file as usual.
// quirk_finfo_of_a_folder_is_fnfErr pins that: the documented results of these calls are fnfErr and the like, none for a folder.
// Evidence: black-box observation on macOS 10.14.4 i386 (vd-upstream/mac-probes/pp598c/nav_filter_folders.c).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __LP64__

int main(void)
{
	printf("PASS file_manager_finfo_folder (no 64-bit API)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void quirk_finfo_of_a_folder_is_fnfErr(const char* dir)
{
	FSRef ref;
	FSCatalogInfo catalog;
	FSSpec spec;
	FInfo info;
	Str255 sub = "\3sub", file = "\5a.txt", missing = "\4none";

	CHECK(FSPathMakeRef((const UInt8*) dir, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoVolume | kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);

	// the folder
	CHECK(FSMakeFSSpec(catalog.volume, (SInt32) catalog.nodeID, sub, &spec) == noErr);
	memset(&info, 0x55, sizeof(info));
	CHECK(FSpGetFInfo(&spec, &info) == fnfErr);
	CHECK(HGetFInfo(catalog.volume, (SInt32) catalog.nodeID, sub, &info) == fnfErr);
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.fileParam.ioNamePtr = sub;
	pb.fileParam.ioVRefNum = catalog.volume;
	pb.fileParam.ioDirID = (SInt32) catalog.nodeID;
	CHECK(PBHGetFInfoSync(&pb) == fnfErr);

	// the file
	CHECK(FSMakeFSSpec(catalog.volume, (SInt32) catalog.nodeID, file, &spec) == noErr);
	CHECK(FSpGetFInfo(&spec, &info) == noErr);
	CHECK(HGetFInfo(catalog.volume, (SInt32) catalog.nodeID, file, &info) == noErr);
	memset(&pb, 0, sizeof(pb));
	pb.fileParam.ioNamePtr = file;
	pb.fileParam.ioVRefNum = catalog.volume;
	pb.fileParam.ioDirID = (SInt32) catalog.nodeID;
	CHECK(PBHGetFInfoSync(&pb) == noErr);

	// a name with nothing behind it
	CHECK(FSMakeFSSpec(catalog.volume, (SInt32) catalog.nodeID, missing, &spec) == fnfErr);
	CHECK(HGetFInfo(catalog.volume, (SInt32) catalog.nodeID, missing, &info) == fnfErr);
}

int main(void)
{
	char dir[] = "/tmp/file_manager_finfo_folderXXXXXX";
	char path[128];
	FILE* f;

	if (!mkdtemp(dir))
		return 1;
	snprintf(path, sizeof(path), "%s/sub", dir);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/a.txt", dir);
	f = fopen(path, "w");
	fputs("x", f);
	fclose(f);

	quirk_finfo_of_a_folder_is_fnfErr(dir);

	snprintf(path, sizeof(path), "%s/a.txt", dir);
	unlink(path);
	snprintf(path, sizeof(path), "%s/sub", dir);
	rmdir(path);
	rmdir(dir);
	if (g_failures) {
		printf("FAIL file_manager_finfo_folder: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS file_manager_finfo_folder\n");
	return 0;
}
#endif
