// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The name of an FSSpec as a partial path (32-bit only). Observed on macOS 10.14.4 i386 (tier 2): a spec made by FSMakeFSSpec for a directory
// whose name is replaced by ":Top:Sub:DATA.txt" (Top being that directory) opens the file through FSpOpenDF, as partial paths are relative to
// parID; a spec of volume 0 and parID 0, which a program may fill in itself, names an item of the default directory by "Name" or ":Name"
// and a folder that is not there is dirNFErr. Build for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: FSSpecs are 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void pstr(unsigned char *p, const char *c) { p[0] = (unsigned char) strlen(c); memcpy(p + 1, c, p[0]); }

static OSErr open_with_name(FSSpec spec, const char *name)
{
	short refNum;
	OSErr err;

	pstr(spec.name, name);
	err = FSpOpenDF(&spec, fsRdPerm, &refNum);
	if (err == noErr)
		FSClose(refNum);
	return err;
}

int main(void)
{
	char dir[] = "/tmp/fsspecpartial-XXXXXX";
	char path[300];
	unsigned char name[256];
	FSSpec colon, zero;
	FSRef ref;
	FSCatalogInfo info;

	if (!mkdtemp(dir))
		return 1;
	snprintf(path, sizeof path, "%s/Top", dir);
	mkdir(path, 0755);
	snprintf(path, sizeof path, "%s/Top/Sub", dir);
	mkdir(path, 0755);
	snprintf(path, sizeof path, "%s/Top/Sub/DATA.txt", dir);
	FILE *f = fopen(path, "w");
	fputs("x", f);
	fclose(f);
	snprintf(path, sizeof path, "%s/Top/File.txt", dir);
	f = fopen(path, "w");
	fputs("y", f);
	fclose(f);
	snprintf(path, sizeof path, "%s/Top", dir);
	CHECK(FSPathMakeRef((const UInt8 *) path, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoNodeID | kFSCatInfoVolume, &info, NULL, NULL, NULL) == noErr);

	// a spec of Top (its parent and its name): a partial path is relative to the parent
	pstr(name, ":");
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, name, &colon) == noErr);
	CHECK(open_with_name(colon, ":Top:Sub:DATA.txt") == noErr);
	CHECK(open_with_name(colon, ":Sub:DATA.txt") == dirNFErr);
	CHECK(open_with_name(colon, "File.txt") == fnfErr);

	// a spec of volume 0 and parID 0: an item of the default directory (the folder that HSetVol sets)
	CHECK(HSetVol(NULL, info.volume, (SInt32) info.nodeID) == noErr);
	memset(&zero, 0, sizeof zero);
	CHECK(open_with_name(zero, "File.txt") == noErr);
	CHECK(open_with_name(zero, ":File.txt") == noErr);
	CHECK(open_with_name(zero, ":Sub:DATA.txt") == noErr);
	CHECK(open_with_name(zero, ":Nope:DATA.txt") == dirNFErr);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}

#endif
