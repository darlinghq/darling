// Copyright (C) 2026 Lubos Dolezel
//
// The parameter block forms of the fork calls (File Manager Reference): PBGetForkSizeSync, PBSetForkSizeSync,
// PBGetForkPositionSync, PBSetForkPositionSync and PBFlushForkSync do what FSGetForkSize, FSSetForkSize, FSGetForkPosition,
// FSSetForkPosition and FSFlushFork do, with the size or position in positionOffset; the Async forms complete with ioResult
// set and run the completion routine with the parameter block (at once here, later on macOS).
//
// Build for i386 or x86_64 and run with `darling shell`.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_completions;
static FSForkIOParam* g_completed;

static void completion(ParmBlkPtr paramBlock)
{
	__sync_fetch_and_add(&g_completions, 1);
	g_completed = (FSForkIOParam*) paramBlock;
}

// An Async call may complete later: ioResult is positive until it has, then the completion routine runs
static void waitFor(FSForkIOParam* pb)
{
	for (int i = 0; i < 2000 && (pb->ioResult > 0 || g_completions == 0); i++)
		usleep(1000);
}

int main(void)
{
	char path[] = "/tmp/fork_pb_callsXXXXXX";
	int fd = mkstemp(path);
	FSRef ref;
	FSForkIOParam pb;
	HFSUniStr255 dataFork;
	char buffer[16];

	if (fd < 0)
	{
		printf("FAIL: no file\n");
		return 1;
	}
	close(fd);
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	CHECK(FSGetDataForkName(&dataFork) == noErr);

	memset(&pb, 0, sizeof pb);
	pb.ref = &ref;
	pb.forkNameLength = dataFork.length;
	pb.forkName = dataFork.unicode;
	pb.permissions = fsRdWrPerm;
	CHECK(PBOpenForkSync(&pb) == noErr);

	// writing, then the size and the position
	pb.ioCompletion = (IOCompletionUPP) completion;   // a UPP is the routine itself
	pb.buffer = (Ptr) "abcdef";
	pb.requestCount = 6;
	pb.positionMode = fsFromStart;
	pb.positionOffset = 0;
	g_completions = 0;
	PBWriteForkAsync(&pb);
	waitFor(&pb);
	CHECK(g_completions == 1 && g_completed == &pb);
	CHECK(pb.ioResult == noErr && pb.actualCount == 6);
	pb.positionOffset = -1;
	CHECK(PBGetForkSizeSync(&pb) == noErr && pb.positionOffset == 6);
	pb.positionMode = fsFromStart;
	pb.positionOffset = 2;
	CHECK(PBSetForkPositionSync(&pb) == noErr);
	pb.positionOffset = -1;
	CHECK(PBGetForkPositionSync(&pb) == noErr && pb.positionOffset == 2);

	// reading
	memset(buffer, 0, sizeof buffer);
	pb.buffer = buffer;
	pb.requestCount = 3;
	pb.positionMode = fsFromStart;
	pb.positionOffset = 2;
	g_completions = 0;
	PBReadForkAsync(&pb);
	waitFor(&pb);
	CHECK(g_completions == 1 && pb.ioResult == noErr && pb.actualCount == 3 && memcmp(buffer, "cde", 3) == 0);

	// a shorter fork
	pb.positionMode = fsFromStart;
	pb.positionOffset = 3;
	g_completions = 0;
	PBSetForkSizeAsync(&pb);
	waitFor(&pb);
	CHECK(g_completions == 1 && pb.ioResult == noErr);
	pb.positionOffset = -1;
	g_completions = 0;
	PBGetForkSizeAsync(&pb);
	waitFor(&pb);
	CHECK(g_completions == 1 && pb.ioResult == noErr && pb.positionOffset == 3);
	CHECK(PBFlushForkSync(&pb) == noErr);
	g_completions = 0;
	PBCloseForkAsync(&pb);
	waitFor(&pb);
	CHECK(g_completions == 1 && pb.ioResult == noErr);

	unlink(path);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
