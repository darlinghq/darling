// Copyright (C) 2026 Lubos Dolezel
//
// The blessed folder of the volume, which the Finder information of PBHGetVInfo names (ioVFndrInfo, first long word): for a native Carbon process it
// is the system's, CoreServices in /System/Library, as on macOS. The classic layer gives the programs of the classic launcher a System Folder of
// their own (tests/m68k-classic/sysfolder1); this test is that a process that is not one does not.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP file_manager_blessed_folder (32-bit only)\n");
	return 0;
}
#else
int main(void)
{
	HParamBlockRec vpb;
	CInfoPBRec cpb;
	Str255 name;
	uint32_t id;

	memset(&vpb, 0, sizeof vpb);
	CHECK(PBHGetVInfoSync(&vpb) == noErr);
	// the Finder information is 32 bytes, the first four the ID with the most significant byte first
	const unsigned char* b = (const unsigned char*) &vpb.volumeParam.ioVFndrInfo[0];
	id = ((uint32_t) b[0] << 24) | ((uint32_t) b[1] << 16) | ((uint32_t) b[2] << 8) | (uint32_t) b[3];
	CHECK(id != 0);
	memset(&cpb, 0, sizeof cpb);
	cpb.dirInfo.ioVRefNum = vpb.volumeParam.ioVRefNum;
	cpb.dirInfo.ioNamePtr = name;
	cpb.dirInfo.ioFDirIndex = -1;
	cpb.dirInfo.ioDrDirID = (SInt32) id;
	CHECK(PBGetCatInfoSync(&cpb) == noErr);
	CHECK(name[0] == 12 && memcmp(name + 1, "CoreServices", 12) == 0);
	if (g_failures == 0)
		printf("PASS file_manager_blessed_folder\n");
	return g_failures != 0;
}
#endif
