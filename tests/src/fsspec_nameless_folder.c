// Copyright (C) 2026 Lubos Dolezel
//
// FSpMakeFSRef of an FSSpec without a name: the directory whose ID the spec carries (the QUIRK observed on macOS
// 10.14.4 i386), and the errors for the root, an unknown directory and the parent of the root.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <limits.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static OSStatus pathOfSpec(short vRef, long dirID, char* path)
{
	FSSpec spec;
	FSRef ref;
	OSStatus e;

	memset(&spec, 0, sizeof(spec));
	spec.vRefNum = vRef;
	spec.parID = dirID;
	e = FSpMakeFSRef(&spec, &ref);
	path[0] = 0;
	if (e == noErr)
		FSRefMakePath(&ref, (UInt8*) path, PATH_MAX);
	return e;
}

#ifdef __LP64__
int main(void)
{
	printf("SKIP fsspec_nameless_folder (32-bit only)\n");
	return 0;
}
#else
int main(void)
{
	char path[PATH_MAX], expected[PATH_MAX];
	short v;
	long d;
	FSRef ref;

	setbuf(stdout, NULL);

	// a folder found with FindFolder, by the boot volume and by volume 0
	CHECK(FindFolder(kOnSystemDisk, kPreferencesFolderType, false, &v, &d) == noErr);
	CHECK(pathOfSpec(v, d, path) == noErr);
	CHECK(FSFindFolder(kUserDomain, kPreferencesFolderType, false, &ref) == noErr);
	FSRefMakePath(&ref, (UInt8*) expected, sizeof(expected));
	CHECK(strlen(path) > 0 && realpath(path, NULL) != NULL);
	{
		char *a = realpath(path, NULL), *b = realpath(expected, NULL);
		CHECK(a && b && strcmp(a, b) == 0);
		free(a);
		free(b);
	}
	CHECK(pathOfSpec(0, d, path) == noErr);

	// the root directory
	CHECK(pathOfSpec(-100, fsRtDirID, path) == noErr && strcmp(path, "/") == 0);

	// the parent of the root is not a directory, an unknown ID is not found
	CHECK(pathOfSpec(-100, fsRtParID, path) == nsvErr);
	CHECK(pathOfSpec(-100, 987654, path) == fnfErr);

	// a name that is absent in a folder is not found
	{
		FSSpec spec;
		memset(&spec, 0, sizeof(spec));
		spec.vRefNum = -100;
		spec.parID = d;
		spec.name[0] = 4;
		memcpy(spec.name + 1, "nope", 4);
		CHECK(FSpMakeFSRef(&spec, &ref) == fnfErr);
	}

	printf(g_failures ? "FAILED %d checks\n" : "PASS fsspec_nameless_folder\n", g_failures);
	return g_failures != 0;
}
#endif
