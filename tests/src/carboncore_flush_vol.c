/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * FlushVol, PBFlushVolSync and FSFlushFork (Inside Macintosh: Files; CarbonCore Files.h): FlushVol writes the
 * volume's buffered data and catalog to the volume, and only that volume's; the volume is named by its volume
 * reference number or by a name, and a name that is none of the volumes' is nsvErr.
 *  - the boot volume, by reference number 0 or by the number HGetVol gives, or by its name, is noErr;
 *  - a volume reference number that is not a volume's and a name with no colon that is not the volume's are nsvErr;
 *  - PBFlushVolSync gives the same result in the parameter block;
 *  - a file written through the fork is flushed by FSFlushFork (noErr) and its data is still there afterwards;
 *  - a fork reference number that is not open is fnOpnErr for FSFlushFork.
 * The File Manager calls with FSSpec-era names exist for 32-bit programs only (FlushVol, PBFlushVolSync); FSFlushFork is in both.
 * On Linux the test harness checks with strace that none of these calls the sync system call.
 */
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
#ifdef __LP64__
	printf("SKIP carboncore_flush_vol: FlushVol is 32-bit only\n");
	return 0;
#else
	Str255 name;
	SInt16 vRefNum = 0;
	SInt32 dirID = 0;

	CHECK(HGetVol(name, &vRefNum, &dirID) == noErr);
	CHECK(FlushVol(NULL, 0) == noErr);
	CHECK(FlushVol(NULL, vRefNum) == noErr);
	CHECK(FlushVol(name, 0) == noErr);
	CHECK(FlushVol(name, vRefNum) == noErr);
	CHECK(FlushVol((ConstStr63Param) "\pnosuchvolume", 0) == nsvErr);
	CHECK(FlushVol(NULL, -50) == nsvErr);

	ParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioVRefNum = vRefNum;
	CHECK(PBFlushVolSync(&pb) == noErr && pb.ioParam.ioResult == noErr);
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioVRefNum = -50;
	CHECK(PBFlushVolSync(&pb) == nsvErr && pb.ioParam.ioResult == nsvErr);

	char path[] = "/tmp/flushvol-XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	close(fd);

	FSRef ref;
	FSIORefNum fork = 0;
	HFSUniStr255 dataFork;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	CHECK(FSGetDataForkName(&dataFork) == noErr);
	CHECK(FSOpenFork(&ref, dataFork.length, dataFork.unicode, fsWrPerm, &fork) == noErr);
	ByteCount written = 0;
	CHECK(FSWriteFork(fork, fsAtMark, 0, 4, "data", &written) == noErr && written == 4);
	CHECK(FSFlushFork(fork) == noErr);
	CHECK(FSCloseFork(fork) == noErr);
	CHECK(FSFlushFork(fork) == fnOpnErr);

	char buffer[8] = { 0 };
	fd = open(path, O_RDONLY);
	CHECK(fd >= 0 && read(fd, buffer, sizeof(buffer)) == 4 && memcmp(buffer, "data", 4) == 0);
	close(fd);
	unlink(path);

	if (failures == 0)
		printf("PASS carboncore_flush_vol\n");
	return failures ? 1 : 0;
#endif
}
