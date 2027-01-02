// Copyright (C) 2026 Lubos Dolezel
//
// The name buffer of PBGetCatInfoSync (32-bit API). With ioFDirIndex 0 the name is an argument (a partial pathname relative to ioDirID) and the buffer is
// left as it is; with a positive index, or -1 (the directory ioDirID itself), the call returns the name of the item in it.
// quirk_catinfo_index_0_leaves_the_name pins the first: on macOS 10.14.4 the buffer is left unchanged (black-box observation, tier 2).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __LP64__

int main(void)
{
	printf("PASS file_manager_catinfo_name (no 64-bit API)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void quirk_catinfo_index_0_leaves_the_name(const char* dir)
{
	FSRef ref;
	FSCatalogInfo catalog;
	CInfoPBRec pb;
	Str255 name;
	Str255 given = "\x0b:sub:a.txt";

	CHECK(FSPathMakeRef((const UInt8*) dir, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoVolume | kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);

	// index 0: the buffer is the argument, and it stays
	memset(&pb, 0, sizeof(pb));
	memcpy(name, given, sizeof(name));
	pb.hFileInfo.ioNamePtr = name;
	pb.hFileInfo.ioVRefNum = catalog.volume;
	pb.hFileInfo.ioDirID = (SInt32) catalog.nodeID;
	pb.hFileInfo.ioFDirIndex = 0;
	CHECK(PBGetCatInfoSync(&pb) == noErr);
	CHECK(memcmp(name, given, sizeof(name)) == 0);
	CHECK(!(pb.hFileInfo.ioFlAttrib & 0x10));
}

static void catinfo_returns_the_name_by_index(const char* dir)
{
	FSRef ref;
	FSCatalogInfo catalog;
	CInfoPBRec pb;
	Str255 name;

	CHECK(FSPathMakeRef((const UInt8*) dir, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoVolume | kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);

	// the folder itself (-1), by its directory ID
	memset(&pb, 0, sizeof(pb));
	memset(name, 0x55, sizeof(name));
	pb.hFileInfo.ioNamePtr = name;
	pb.hFileInfo.ioVRefNum = catalog.volume;
	pb.hFileInfo.ioDirID = (SInt32) catalog.nodeID;
	pb.hFileInfo.ioFDirIndex = -1;
	CHECK(PBGetCatInfoSync(&pb) == noErr);
	CHECK(name[0] == strlen(strrchr(dir, '/') + 1) && memcmp(name + 1, strrchr(dir, '/') + 1, name[0]) == 0);

	// the first item of the folder
	memset(&pb, 0, sizeof(pb));
	memset(name, 0x55, sizeof(name));
	pb.hFileInfo.ioNamePtr = name;
	pb.hFileInfo.ioVRefNum = catalog.volume;
	pb.hFileInfo.ioDirID = (SInt32) catalog.nodeID;
	pb.hFileInfo.ioFDirIndex = 1;
	CHECK(PBGetCatInfoSync(&pb) == noErr);
	CHECK(name[0] == 3 && memcmp(name + 1, "sub", 3) == 0);
}

int main(void)
{
	char dir[] = "/tmp/file_manager_catinfo_nameXXXXXX";
	char path[128];
	FILE* f;

	if (!mkdtemp(dir))
		return 1;
	snprintf(path, sizeof(path), "%s/sub", dir);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/sub/a.txt", dir);
	f = fopen(path, "w");
	fputs("x", f);
	fclose(f);

	quirk_catinfo_index_0_leaves_the_name(dir);
	catinfo_returns_the_name_by_index(dir);

	snprintf(path, sizeof(path), "%s/sub/a.txt", dir);
	unlink(path);
	snprintf(path, sizeof(path), "%s/sub", dir);
	rmdir(path);
	rmdir(dir);
	if (g_failures) {
		printf("FAIL file_manager_catinfo_name: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS file_manager_catinfo_name\n");
	return 0;
}
#endif
