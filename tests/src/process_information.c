// Copyright (C) 2026 Lubos Dolezel
//
// GetProcessInformation(): the 32-bit record of the Process Manager with the file of the application (an FSSpec),
// the type, signature, mode and launch date, and the lengths of the record that are accepted. The values the
// reference leaves open are those of Mojave 10.14.4 i386 (marked QUIRK in the sources). The call crashes in 64-bit
// processes on macOS with this record (see process_manager.c), so the checks are 32-bit only.
#include <Carbon/Carbon.h>
#include <libgen.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
#ifndef __LP64__
	ProcessSerialNumber me, bad = { 0, 99999 };
	// room for the extended record (72 bytes) whatever the length says
	union { struct ProcessInfoRec info; char bytes[128]; } u;
	Str255 name;
	FSSpec spec;
	char exe[1024], exeCopy[1024];
	uint32_t size = sizeof(exe);

	setvbuf(stdout, NULL, _IONBF, 0);
	CHECK(GetCurrentProcess(&me) == noErr);
	memset(&u, 0, sizeof(u));
	memset(&spec, 0xAA, sizeof(spec));
	u.info.processInfoLength = sizeof(struct ProcessInfoRec);
	u.info.processName = name;
	u.info.processAppSpec = &spec;
	CHECK(GetProcessInformation(&me, &u.info) == noErr);
	CHECK(u.info.processNumber.highLongOfPSN == me.highLongOfPSN && u.info.processNumber.lowLongOfPSN == me.lowLongOfPSN);
	// QUIRK (see GetProcessInformation): an application of type APPL and signature four question marks, that is aware of high-level events
	CHECK(u.info.processType == 'APPL' && u.info.processSignature == 0x3F3F3F3F);
	CHECK(u.info.processMode == (modeCanBackground | modeGetFrontClicks | mode32BitCompatible | modeHighLevelEventAware | modeLocalAndRemoteHLEvents));
	CHECK(u.info.processLaunchDate != 0);
	CHECK(u.info.processLauncher.highLongOfPSN == 0 && u.info.processLauncher.lowLongOfPSN == 0);
	CHECK(u.info.processAppSpec == &spec && u.info.processName == name && name[0] > 0);

	// The file of the application is the executable: on the boot volume, in the directory of the executable
	CHECK(_NSGetExecutablePath(exe, &size) == 0);
	strlcpy(exeCopy, exe, sizeof(exeCopy));
	CHECK(spec.vRefNum == -100 && spec.parID != 0);
	CHECK(spec.name[0] == strlen(basename(exeCopy)) && memcmp(spec.name + 1, basename(exeCopy), spec.name[0]) == 0);
	{
		FSRef ref;
		char path[1024], real[1024];

		CHECK(FSpMakeFSRef(&spec, &ref) == noErr && FSRefMakePath(&ref, (UInt8*) path, sizeof(path)) == noErr);
		CHECK(realpath(path, real) && realpath(exe, exeCopy) && strcmp(real, exeCopy) == 0);
	}

	// The record of a process that is not there; no buffers asked for
	u.info.processInfoLength = sizeof(struct ProcessInfoRec);
	CHECK(GetProcessInformation(&bad, &u.info) == procNotFound);
	memset(&u, 0, sizeof(u));
	u.info.processInfoLength = sizeof(struct ProcessInfoRec);
	CHECK(GetProcessInformation(&me, &u.info) == noErr && u.info.processType == 'APPL');

	// QUIRK: the length of the record is not checked: a short one and a long one are accepted
	for (UInt32 length = 59; length <= 72; length += 13) {
		memset(&u, 0, sizeof(u));
		u.info.processInfoLength = length;
		u.info.processName = name;
		CHECK(GetProcessInformation(&me, &u.info) == noErr);
		CHECK(u.info.processInfoLength == length && u.info.processNumber.lowLongOfPSN == me.lowLongOfPSN);
		CHECK(u.info.processType == 'APPL');
	}
#endif
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
