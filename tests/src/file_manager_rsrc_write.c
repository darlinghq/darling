// Copyright (C) 2026 Lubos Dolezel
//
// The resource fork of a file that has none: opened for reading it is eofErr, opened for writing (fsWrPerm or fsRdWrPerm) it is an
// empty fork that can be written, and what was written is the file's resource fork when the fork is flushed or closed.
// Observed on macOS 10.14.4 i386 (FSOpenFork and PBHOpenRF) and macOS 26.7.3 x86_64 (vd-upstream/mac-probes/rf.c); the
// QUIRK comment in FileManager.cpp names this test. Build for x86_64 and i386.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_ERR(expr, expected) do { OSStatus e_ = (expr); if (e_ != (expected)) { printf("FAIL %d: %s returned %d, expected %d\n", __LINE__, #expr, (int) e_, (int) (expected)); g_failures++; } } while (0)

static OSErr openRsrc(const FSRef* ref, SInt8 perm, FSIORefNum* fork)
{
	HFSUniStr255 name;
	FSGetResourceForkName(&name);
	return FSOpenFork(ref, name.length, name.unicode, perm, fork);
}

static void makeFile(char* path, FSRef* ref)
{
	strcpy(path, "/tmp/rsrc-write-XXXXXX");
	int fd = mkstemp(path);
	if (fd >= 0)
	{
		write(fd, "data", 4);
		close(fd);
	}
	FSPathMakeRef((const UInt8*) path, ref, NULL);
}

int main(void)
{
	char path[64];
	FSRef ref;
	FSIORefNum fork;
	char buf[16];
	ByteCount got;
	SInt64 size;

	makeFile(path, &ref);
	CHECK(getxattr(path, "com.apple.ResourceFork", NULL, 0, 0, 0) < 0);
	// read-only: no resource fork
	CHECK_ERR(openRsrc(&ref, fsRdPerm, &fork), eofErr);
	// write: an empty fork, written and read back, stored when it is closed
	CHECK_ERR(openRsrc(&ref, fsWrPerm, &fork), noErr);
	CHECK_ERR(FSGetForkSize(fork, &size), noErr);
	CHECK(size == 0);
	CHECK_ERR(FSWriteFork(fork, fsFromStart, 0, 5, "hello", &got), noErr);
	CHECK(got == 5);
	CHECK_ERR(FSGetForkSize(fork, &size), noErr);
	CHECK(size == 5);
	memset(buf, 0, sizeof(buf));
	CHECK_ERR(FSReadFork(fork, fsFromStart, 0, 5, buf, &got), noErr);
	CHECK(got == 5 && memcmp(buf, "hello", 5) == 0);
	CHECK_ERR(FSCloseFork(fork), noErr);
	CHECK(getxattr(path, "com.apple.ResourceFork", buf, sizeof(buf), 0, 0) == 5);
	CHECK(memcmp(buf, "hello", 5) == 0);
	FSCatalogInfo info;
	CHECK_ERR(FSGetCatalogInfo(&ref, kFSCatInfoRsrcSizes, &info, NULL, NULL, NULL), noErr);
	CHECK(info.rsrcLogicalSize == 5);

	// read-only now works, and writing to it does not
	CHECK_ERR(openRsrc(&ref, fsRdPerm, &fork), noErr);
	CHECK_ERR(FSGetForkSize(fork, &size), noErr);
	CHECK(size == 5);
	CHECK_ERR(FSWriteFork(fork, fsFromStart, 0, 1, "J", &got), wrPermErr);
	CHECK_ERR(FSSetForkSize(fork, fsFromStart, 1), wrPermErr);
	CHECK_ERR(FSCloseFork(fork), noErr);

	// read and write: overwrite, extend past the end, cut, flush
	CHECK_ERR(openRsrc(&ref, fsRdWrPerm, &fork), noErr);
	CHECK_ERR(FSWriteFork(fork, fsFromStart, 0, 1, "J", &got), noErr);
	CHECK_ERR(FSWriteFork(fork, fsFromLEOF, 0, 3, "abc", &got), noErr);
	CHECK_ERR(FSGetForkSize(fork, &size), noErr);
	CHECK(size == 8);
	CHECK_ERR(FSFlushFork(fork), noErr);
	CHECK(getxattr(path, "com.apple.ResourceFork", buf, sizeof(buf), 0, 0) == 8);
	CHECK(memcmp(buf, "Jelloabc", 8) == 0);
	CHECK_ERR(FSSetForkSize(fork, fsFromStart, 4), noErr);
	CHECK_ERR(FSCloseFork(fork), noErr);
	CHECK(getxattr(path, "com.apple.ResourceFork", buf, sizeof(buf), 0, 0) == 4);
	CHECK(memcmp(buf, "Jell", 4) == 0);

	// a fork opened for writing and not written to leaves the file as it was
	unlink(path);
	makeFile(path, &ref);
	CHECK_ERR(openRsrc(&ref, fsRdWrPerm, &fork), noErr);
	CHECK_ERR(FSCloseFork(fork), noErr);
	CHECK(getxattr(path, "com.apple.ResourceFork", NULL, 0, 0, 0) < 0);

#ifndef __LP64__
	// PBHOpenRF: the same (fsWrPerm, fsRdWrPerm and fsRdPerm)
	{
		FSCatalogInfo parent;
		FSRef dir;
		char dirPath[64] = "/tmp";
		FSPathMakeRef((const UInt8*) dirPath, &dir, NULL);
		CHECK_ERR(FSGetCatalogInfo(&dir, kFSCatInfoVolume | kFSCatInfoNodeID, &parent, NULL, NULL, NULL), noErr);
		const char* leaf = strrchr(path, '/') + 1;
		Str255 name;
		name[0] = (unsigned char) strlen(leaf);
		memcpy(name + 1, leaf, name[0]);
		short refNum;
		CHECK_ERR(HOpenRF(parent.volume, parent.nodeID, name, fsRdPerm, &refNum), eofErr);
		CHECK_ERR(HOpenRF(parent.volume, parent.nodeID, name, fsWrPerm, &refNum), noErr);
		long count = 5;
		CHECK_ERR(FSWrite(refNum, &count, "hello"), noErr);
		long eof = -1;
		CHECK_ERR(GetEOF(refNum, &eof), noErr);
		CHECK(eof == 5);
		CHECK_ERR(FSClose(refNum), noErr);
		CHECK(getxattr(path, "com.apple.ResourceFork", buf, sizeof(buf), 0, 0) == 5);
	}
#endif

	unlink(path);
	printf(g_failures ? "FAILED: %d\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
