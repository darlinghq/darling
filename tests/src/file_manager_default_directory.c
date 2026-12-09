// Copyright (C) 2026 Lubos Dolezel
//
// The default directory. HSetVol makes a directory the default volume and directory, and the calls that take a volume and a
// directory ID where 0 and 0 mean the default (FSMakeFSSpec, PBMakeFSRefUnicode) use it, the same as the calls of the
// HFS parameter block family (HGetVol, HOpen, ...) do: not the working directory of the process. (Inside Macintosh: Files,
// "Specifying a Volume": a volume reference number of 0 is the default volume, and a directory ID of 0 the default directory.)
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP file_manager_default_directory (32-bit only)\n");
	return 0;
}
#else
int main(void)
{
	char dir[] = "/tmp/file_manager_default_dir.XXXXXX";
	char file[600];
	CHECK(mkdtemp(dir) != NULL);
	snprintf(file, sizeof(file), "%s/probe.txt", dir);
	FILE* f = fopen(file, "w");
	CHECK(f != NULL);
	if (f)
		fclose(f);

	FSRef dirRef;
	FSCatalogInfo cat;
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&dirRef, kFSCatInfoNodeID | kFSCatInfoVolume, &cat, NULL, NULL, NULL) == noErr);
	const SInt32 dirID = (SInt32) cat.nodeID;

	// the process's working directory is another directory, so that it cannot be mistaken for the default one
	CHECK(chdir("/") == 0);
	CHECK(HSetVol(NULL, cat.volume, dirID) == noErr);

	FSSpec spec;
	Str255 name = { 10, 'p', 'r', 'o', 'b', 'e', '.', 't', 'x', 't' };
	CHECK(FSMakeFSSpec(0, 0, name, &spec) == noErr);
	CHECK(spec.parID == dirID);
	Str255 missing = { 6, 'n', 'o', 'f', 'i', 'l', 'e' };
	CHECK(FSMakeFSSpec(0, 0, missing, &spec) == fnfErr);
	CHECK(spec.parID == dirID);

	FSVolumeRefNum vRef;
	SInt32 defaultID;
	CHECK(HGetVol(NULL, &vRef, &defaultID) == noErr && defaultID == dirID);

	// a reference to the file, by the same default directory (the directory ID 0)
	FSRef ref;
	FSRefParam pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioNamePtr = name;
	pb.newRef = &ref;
	CHECK(PBMakeFSRefSync(&pb) == noErr);
	char path[600];
	CHECK(FSRefMakePath(&ref, (UInt8*) path, sizeof(path)) == noErr);
	CHECK(strstr(path, "probe.txt") != NULL);

	unlink(file);
	rmdir(dir);
	printf(g_failures == 0 ? "PASS\n" : "FAIL\n");
	return g_failures != 0;
}
#endif
