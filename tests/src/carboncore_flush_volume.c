/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * FSFlushVolume: noErr for the volume that holds the root directory, nsvErr for 0 and for numbers that are no
 * volume's (the results of macOS 26.7.3).
 */
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	FSRef root;
	FSCatalogInfo info;

	CHECK(FSPathMakeRef((const UInt8 *) "/", &root, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&root, kFSCatInfoVolume, &info, NULL, NULL, NULL) == noErr);
	CHECK(FSFlushVolume(info.volume) == noErr);
	CHECK(FSFlushVolume(info.volume) == noErr);
	CHECK(FSFlushVolume(0) == nsvErr);
	CHECK(FSFlushVolume(-12345) == nsvErr);
	CHECK(FSFlushVolume(12345) == nsvErr);
	printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
	return failures != 0;
}
