// Copyright (C) 2026 Lubos Dolezel
//
// The Finder information of FSGetCatalogInfo and FSSetCatalogInfo (File Manager Reference): in an FSCatalogInfo it is a FileInfo and an ExtendedFileInfo, or for
// a folder a FolderInfo and an ExtendedFolderInfo, in the byte order of the program, while the extended attribute com.apple.FinderInfo is
// big-endian. Each half is set without a change to the other. The expected bytes were observed black-box on Mojave 10.14.4, i386 and x86_64.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <fcntl.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static const char kName[] = "com.apple.FinderInfo";

static void checkItem(const char* path, const UInt8 swapped[32])
{
	UInt8 raw[32], now[32], want[32];
	FSCatalogInfo info;
	FSRef ref;

	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	memset(&info, 0xAA, sizeof(info));
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo | kFSCatInfoFinderXInfo, &info, NULL, NULL, NULL) == noErr);
	memset(now, 0, sizeof(now));
	CHECK(!memcmp(info.finderInfo, now, 16) && !memcmp(info.extFinderInfo, now, 16));

	for (int i = 0; i < 32; i++)
		raw[i] = (UInt8) (i + 1);
	CHECK(setxattr(path, kName, raw, sizeof(raw), 0, 0) == 0);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo | kFSCatInfoFinderXInfo, &info, NULL, NULL, NULL) == noErr);
	CHECK(!memcmp(info.finderInfo, swapped, 16) && !memcmp(info.extFinderInfo, swapped + 16, 16));

	// one half, then the other
	for (int i = 0; i < 32; i++)
		(i < 16 ? info.finderInfo : info.extFinderInfo)[i & 15] = (UInt8) (i + 0x41);
	for (int i = 0; i < 32; i++)
		want[i] = i < 16 ? swapped[i] + 0x40 : raw[i];
	CHECK(FSSetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info) == noErr);
	CHECK(getxattr(path, kName, now, sizeof(now), 0, 0) == 32 && !memcmp(now, want, 32));
	for (int i = 16; i < 32; i++)
		want[i] = swapped[i] + 0x40;
	CHECK(FSSetCatalogInfo(&ref, kFSCatInfoFinderXInfo, &info) == noErr);
	CHECK(getxattr(path, kName, now, sizeof(now), 0, 0) == 32 && !memcmp(now, want, 32));
}

int main(void)
{
	static const UInt8 file[32] = { 4, 3, 2, 1, 8, 7, 6, 5, 10, 9, 12, 11, 14, 13, 16, 15,
		18, 17, 20, 19, 22, 21, 24, 23, 26, 25, 28, 27, 32, 31, 30, 29 };
	static const UInt8 folder[32] = { 2, 1, 4, 3, 6, 5, 8, 7, 10, 9, 12, 11, 14, 13, 16, 15,
		18, 17, 20, 19, 24, 23, 22, 21, 26, 25, 28, 27, 32, 31, 30, 29 };
	char dir[] = "/tmp/finderinfoXXXXXX", path[64];

	CHECK(mkdtemp(dir) != NULL);
	checkItem(dir, folder);
	snprintf(path, sizeof(path), "%s/file", dir);
	close(open(path, O_CREAT | O_WRONLY, 0644));
	checkItem(path, file);

	// the type of a file as programs read it
	FSRef ref;
	FSCatalogInfo info;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) == noErr);
	const OSType types[2] = { 'TEXT', 'ttxt' };
	memcpy(info.finderInfo, types, sizeof(types));
	CHECK(FSSetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info) == noErr);
	char raw[32] = { 0 };
	CHECK(getxattr(path, kName, raw, sizeof(raw), 0, 0) == 32 && !memcmp(raw, "TEXTttxt", 8));

	unlink(path);
	rmdir(dir);
	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
