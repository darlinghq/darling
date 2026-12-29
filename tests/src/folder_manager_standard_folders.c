// Copyright (C) 2026 Lubos Dolezel
//
// The standard folders of the Folder Manager: FSFindFolder() (and FindFolder() in 32-bit) for the folder types and
// the kinds of volume reference. Contract: Folder Manager Reference; which domain a volume reference that is not a
// domain picks, and the error for an unknown type, are those of Mojave 10.14.4 i386 (marked QUIRK in the sources).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const char* g_home;

// The path of the folder, or "" when there is none
static OSStatus pathOf(short vRefNum, OSType type, Boolean create, char* path)
{
	FSRef ref;
	OSStatus status = FSFindFolder(vRefNum, type, create, &ref);

	path[0] = 0;
	if (status == noErr && FSRefMakePath(&ref, (UInt8*) path, 1024) != noErr)
		return ioErr;
	return status;
}

static Boolean folderIs(short vRefNum, OSType type, const char* expected)
{
	char path[1024], full[1024];

	if (expected[0] == '~')
		snprintf(full, sizeof(full), "%s%s", g_home, expected + 1);
	else
		snprintf(full, sizeof(full), "%s", expected);
	// The folder is made when it is not there, as the program asks for it
	OSStatus status = pathOf(vRefNum, type, true, path);

	// (a folder of the user may be a link to somewhere else in the file system: the real paths are compared)
	char realFound[1024], realExpected[1024];

	if (status == noErr && realpath(path, realFound) && realpath(full, realExpected))
		return strcmp(realFound, realExpected) == 0;
	if (status != noErr || strcmp(path, full) != 0)
	{
		printf("  folder %.4s in %d: status %d, '%s', expected '%s'\n", (char*) &(OSType){ CFSwapInt32HostToBig(type) }, vRefNum, (int) status, path, full);
		return false;
	}
	return true;
}

int main(void)
{
	char path[1024];

	setvbuf(stdout, NULL, _IONBF, 0);
	g_home = getenv("HOME");
	CHECK(g_home && g_home[0]);

	// The folders of the user, whichever way the user is asked for
	CHECK(folderIs(kUserDomain, 'pref', "~/Library/Preferences"));
	CHECK(folderIs(kOnSystemDisk, 'pref', "~/Library/Preferences"));
	CHECK(folderIs(kOnAppropriateDisk, 'pref', "~/Library/Preferences"));
	CHECK(folderIs(0, 'pref', "~/Library/Preferences"));
	CHECK(folderIs(kUserDomain, 'asup', "~/Library/Application Support"));
	CHECK(folderIs(kUserDomain, 'docs', "~/Documents"));
	CHECK(folderIs(kUserDomain, 'cach', "~/Library/Caches"));
	CHECK(folderIs(kUserDomain, 'font', "~/Library/Fonts"));
	CHECK(folderIs(kUserDomain, 'dlib', "~/Library"));
	CHECK(folderIs(kUserDomain, 'dtop', "~"));

	// The folder of the items deleted at the next boot: the user domain only (the path and the errors of the other
	// domains are those of Mojave 10.14.4 and macOS 26.7.3)
	CHECK(folderIs(kUserDomain, kChewableItemsFolderType, "~/Library/Caches/Cleanup At Startup"));
	CHECK(pathOf(kOnSystemDisk, kChewableItemsFolderType, false, path) == fnfErr);
	CHECK(pathOf(kLocalDomain, kChewableItemsFolderType, false, path) == fnfErr);

	// QUIRK (see standardFolder): the computer's and the system's folders are the ones of their domains, and a
	// volume reference that is not a domain picks the domain by the type of the folder
	CHECK(folderIs(kLocalDomain, 'pref', "/Library/Preferences"));
	CHECK(folderIs(-100, 'pref', "/Library/Preferences"));
	CHECK(folderIs(kLocalDomain, 'dlib', "/Library"));
	CHECK(folderIs(kLocalDomain, 'apps', "/Applications"));
	CHECK(folderIs(kOnSystemDisk, 'asup', "/Library/Application Support"));
	CHECK(folderIs(0, 'asup', "/Library/Application Support"));
	CHECK(folderIs(kOnSystemDisk, 'macs', "/System"));

	// A folder that is not there is not made unless the program says so
	CHECK(pathOf(kUserDomain, 'pref', false, path) == noErr);
	// QUIRK (see standardFolder): an unknown folder type is fnfErr
	CHECK(pathOf(kUserDomain, 'zzzz', false, path) == fnfErr);

#ifndef __LP64__
	{
		short vRefNum = 0x1111;
		long dirID = 0x2222;

		CHECK(FindFolder(kUserDomain, 'pref', true, &vRefNum, &dirID) == noErr);
		CHECK(vRefNum == -100 && dirID != 0x2222 && dirID != 0);
			CHECK(FindFolder(kUserDomain, 'zzzz', false, &vRefNum, &dirID) == fnfErr);
	}
#endif
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
