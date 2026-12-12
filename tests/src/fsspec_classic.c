// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test: the classic form of an FSSpec for a directory (32-bit only), asked for with __FileManagerUseClassicSpecs, which the launcher of
// classic programs calls. Without the request, FSMakeFSSpec of an empty name or a colon gives the directory's own name and its parent, as
// macOS does (fsspec_calls.c). With it, it gives the directory itself as parID and an empty name, and a program that puts the name of an item
// or a partial path ":Sub:file" in the name field reaches what the directory holds with FSpOpenDF and FSpGetFInfo. Build for i386.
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

extern void __FileManagerUseClassicSpecs(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void pstr(unsigned char *p, const char *c) { p[0] = (unsigned char) strlen(c); memcpy(p + 1, c, p[0]); }

int main(void)
{
	char dir[] = "/tmp/fsspecclassic-XXXXXX";
	char path[300];
	unsigned char name[256];
	FSSpec colon, empty, other;
	FSRef ref;
	FSCatalogInfo info;
	short refNum;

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

	// without the request: the directory's own name, its parent as parID
	pstr(name, ":");
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, name, &colon) == noErr);
	CHECK(colon.name[0] == 3 && memcmp(colon.name + 1, "Top", 3) == 0 && colon.parID != (SInt32) info.nodeID);

	__FileManagerUseClassicSpecs(1);
	pstr(name, ":");
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, name, &colon) == noErr);
	CHECK(colon.parID == (SInt32) info.nodeID && colon.name[0] == 0);
	pstr(name, "");
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, name, &empty) == noErr);
	CHECK(empty.parID == (SInt32) info.nodeID && empty.name[0] == 0);

	// the name field takes an item of the directory and partial paths
	other = colon;
	pstr(other.name, "File.txt");
	CHECK(FSpOpenDF(&other, fsRdPerm, &refNum) == noErr);
	FSClose(refNum);
	other = colon;
	pstr(other.name, ":Sub:DATA.txt");
	CHECK(FSpOpenDF(&other, fsRdPerm, &refNum) == noErr);
	FSClose(refNum);
	other = colon;
	pstr(other.name, ":Sub:Missing.txt");
	CHECK(FSpOpenDF(&other, fsRdPerm, &refNum) == fnfErr);

	// a name that is an item still gives its own spec, as before
	pstr(name, "File.txt");
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, name, &other) == noErr);
	CHECK(other.parID == (SInt32) info.nodeID && other.name[0] == 8);
	__FileManagerUseClassicSpecs(0);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}

#endif
