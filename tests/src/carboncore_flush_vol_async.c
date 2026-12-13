/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * FlushVol and PBFlushVolSync return once the volume flush has been started; the flush itself runs in the
 * background (a QUIRK of Darling's File Manager: the volume is the host file system, which the kernel writes
 * back on its own, and waiting for it makes every save wait for all other writes of the host).
 *  - the results are the same as for a waiting flush: noErr for the boot volume, nsvErr for a volume that is not one;
 *  - many calls in a row are all noErr and cheap (a flush already running is not queued more than once);
 *  - with a large file of dirty data written to the same file system, FlushVol returns before a wait for that data could end (the pinned behaviour: it fails if FlushVol waits for the volume);
 *  - FSFlushFork is still a per-file flush and works.
 * FlushVol is 32-bit only.
 */
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(void)
{
#ifdef __LP64__
	printf("SKIP carboncore_flush_vol_async: FlushVol is 32-bit only\n");
	return 0;
#else
	Str255 name;
	SInt16 vRefNum = 0;
	SInt32 dirID = 0;

	CHECK(HGetVol(name, &vRefNum, &dirID) == noErr);
	CHECK(FlushVol(NULL, 0) == noErr);
	CHECK(FlushVol(name, vRefNum) == noErr);
	CHECK(FlushVol(NULL, -50) == nsvErr);
	CHECK(FlushVol((ConstStr63Param) "\pnosuchvolume", 0) == nsvErr);

	ParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioVRefNum = -50;
	CHECK(PBFlushVolSync(&pb) == nsvErr && pb.ioParam.ioResult == nsvErr);
	memset(&pb, 0, sizeof(pb));
	CHECK(PBFlushVolSync(&pb) == noErr && pb.ioParam.ioResult == noErr);

	int i, bad = 0;
	double t0 = now();
	for (i = 0; i < 2000; i++)
		if (FlushVol(NULL, 0) != noErr)
			bad++;
	CHECK(bad == 0);
	CHECK(now() - t0 < 1.0);

	/* About 1 GiB of dirty data on the file system of the prefix. */
	char path[] = "/tmp/flushvol-async-XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	static char chunk[1 << 20];
	memset(chunk, 0x5a, sizeof(chunk));
	for (i = 0; i < 1024; i++)
		if (write(fd, chunk, sizeof(chunk)) != (ssize_t) sizeof(chunk))
			break;
	CHECK(i == 1024);

	double a = now();
	OSErr err = FlushVol(NULL, 0);
	double flushVol = now() - a;
	CHECK(err == noErr);
	printf("FlushVol %.3f s\n", flushVol);
	CHECK(flushVol < 0.25);
	close(fd);
	unlink(path);

	/* A per-file flush still works. */
	char path2[] = "/tmp/flushvol-fork-XXXXXX";
	fd = mkstemp(path2);
	CHECK(fd >= 0);
	close(fd);
	FSRef ref;
	FSIORefNum fork = 0;
	HFSUniStr255 dataFork;
	CHECK(FSPathMakeRef((const UInt8*) path2, &ref, NULL) == noErr);
	CHECK(FSGetDataForkName(&dataFork) == noErr);
	CHECK(FSOpenFork(&ref, dataFork.length, dataFork.unicode, fsWrPerm, &fork) == noErr);
	ByteCount written = 0;
	CHECK(FSWriteFork(fork, fsAtMark, 0, 4, "data", &written) == noErr && written == 4);
	CHECK(FSFlushFork(fork) == noErr);
	CHECK(FSCloseFork(fork) == noErr);
	CHECK(FSFlushFork(fork) == fnOpnErr);
	unlink(path2);

	if (failures == 0)
		printf("PASS carboncore_flush_vol_async\n");
	return failures ? 1 : 0;
#endif
}
