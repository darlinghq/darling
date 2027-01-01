// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static unsigned completions;

static void finished(ParmBlkPtr block)
{
	__atomic_add_fetch(&completions, 1, __ATOMIC_RELEASE);
}

static Boolean completed(unsigned expected)
{
	for (unsigned i = 0; i < 500 && __atomic_load_n(&completions, __ATOMIC_ACQUIRE) < expected; ++i)
		usleep(10000);
	return __atomic_load_n(&completions, __ATOMIC_ACQUIRE) == expected;
}

int main(void)
{
	char dir[] = "/tmp/carbon-fork.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	FSRef root, child, async_child;
	CHECK(FSPathMakeRef((const UInt8*) dir, &root, NULL) == noErr);
	IOCompletionUPP completion = NewIOCompletionUPP(finished);
	const UniChar child_name[] = {'s', 'y', 'n', 'c'};
	const UniChar async_name[] = {'a', 's', 'y', 'n', 'c'};
	FSRefForkIOParam create = {0};
	create.parentRef = &root;
	create.name = child_name;
	create.nameLength = sizeof(child_name) / sizeof(*child_name);
	create.permissions = fsRdWrPerm;
	create.newRef = &child;
	CHECK(PBCreateFileAndOpenForkUnicodeSync(&create) == noErr);
	SInt16 fd = create.forkRefNum;

	create.name = async_name;
	create.nameLength = sizeof(async_name) / sizeof(*async_name);
	create.newRef = &async_child;
	create.ioCompletion = completion;
	PBCreateFileAndOpenForkUnicodeAsync(&create);
	CHECK(completed(1) && create.ioResult == noErr);

	FSForkCBInfoParam fork = {0};
	fork.desiredRefNum = fd;
	CHECK(PBGetForkCBInfoSync(&fork) == noErr && fork.actualRefNum == fd);
	fork.ioCompletion = completion;
	PBGetForkCBInfoAsync(&fork);
	CHECK(completed(2) && fork.ioResult == noErr && fork.actualRefNum == fd);

	UInt64 offset = 0;
	CHECK(FSLockRange(fd, fsFromStart, 0, 1, &offset) == noErr && offset == 0);
	CHECK(FSUnlockRange(fd, fsFromStart, 0, 1, &offset) == noErr);
	FSRangeLockParam range = {0};
	range.forkRefNum = fd;
	range.requestCount = 1;
	range.positionMode = fsFromStart;
	CHECK(PBXLockRangeSync(&range) == noErr && PBXUnlockRangeSync(&range) == noErr);
	range.ioCompletion = completion;
	CHECK(PBXLockRangeAsync(&range) == noErr);
	CHECK(completed(3) && range.ioResult == noErr);
	CHECK(PBXUnlockRangeAsync(&range) == noErr);
	CHECK(completed(4) && range.ioResult == noErr);

	FSVolumeInfoParam volume = {0};
	volume.volumeIndex = 1;
	CHECK(PBGetVolumeInfoSync(&volume) == noErr);
	volume.ioCompletion = completion;
	PBGetVolumeInfoAsync(&volume);
	CHECK(completed(5) && volume.ioResult == noErr);
	CHECK(FSSetVolumeInfo(volume.ioVRefNum, kFSVolInfoBackupDate, NULL) != noErr);
	volume.whichInfo = kFSVolInfoBackupDate;
	CHECK(PBSetVolumeInfoSync(&volume) != noErr);
	PBSetVolumeInfoAsync(&volume);
	CHECK(completed(6) && volume.ioResult != noErr);

	// Invalid indices exercise legacy metadata calls without changing a real volume.
	HParamBlockRec legacy = {0};
	legacy.volumeParam.ioVRefNum = -32767;
	CHECK(PBSetVInfoSync(&legacy) != noErr);
	legacy.volumeParam.ioCompletion = completion;
	PBSetVInfoAsync(&legacy);
	CHECK(completed(7) && legacy.volumeParam.ioResult != noErr);
	// The documented behaviour of the wait and of PBGetXCatInfo. Mac OS X 10.14 does not pass these: it returns paramErr
	CHECK(PBWaitIOComplete((ParmBlkPtr) &legacy, 0) == legacy.volumeParam.ioResult);

	FSSpec spec;
	CHECK(FSGetCatalogInfo(&child, 0, NULL, NULL, &spec, NULL) == noErr);
	XCInfoPBRec catalog = {0};
	catalog.ioDirID = spec.parID;
	catalog.ioVRefNum = spec.vRefNum;
	catalog.ioNamePtr = spec.name;
	Str255 short_name = {0};
	catalog.ioShortNamePtr = short_name;
	CHECK(PBGetXCatInfoSync(&catalog) == noErr);
	catalog.ioCompletion = (ProcPtr) completion;
	PBGetXCatInfoAsync(&catalog);
	CHECK(completed(8) && catalog.ioResult == noErr);

	DisposeIOCompletionUPP(completion);
	CHECK(FSCloseFork(fd) == noErr && FSCloseFork(create.forkRefNum) == noErr);
	CHECK(FSDeleteObject(&child) == noErr && FSDeleteObject(&async_child) == noErr);
	CHECK(rmdir(dir) == 0);
	return 0;
}
