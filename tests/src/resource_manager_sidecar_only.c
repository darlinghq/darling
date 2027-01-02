// Copyright (C) 2026 Lubos Dolezel
//
// A file that exists only as its AppleDouble sidecar "._name" (a file with a resource fork and no data fork, as an archive tool unpacks it) is a
// file with an empty data fork (Inside Macintosh: Files), so the Resource Manager opens its resource fork: FSpOpenResFile, HOpenResFile and
// OpenResFile (a name in the default directory) all give a reference number and the resources of the sidecar, and the empty data file is made, as
// the File Manager makes it when a program opens a fork. A name with no sidecar is still not found (ResErr fnfErr, reference number -1).
// 32-bit only. Build for i386 with -fpascal-strings.
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void be16(unsigned char* p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void be32(unsigned char* p, unsigned long v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

// The bytes of a resource fork with one resource, 'TEST' 128, whose data is "hello" (Inside Macintosh: More Macintosh Toolbox, "Resource File Format")
static size_t makeFork(unsigned char* f)
{
	const unsigned dataOff = 256, dataLen = 4 + 5, mapOff = dataOff + dataLen, mapLen = 28 + 2 + 8 + 12;
	memset(f, 0, mapOff + mapLen);
	be32(f, dataOff);
	be32(f + 4, mapOff);
	be32(f + 8, dataLen);
	be32(f + 12, mapLen);
	be32(f + dataOff, 5);
	memcpy(f + dataOff + 4, "hello", 5);
	unsigned char* m = f + mapOff;
	be32(m, dataOff);
	be32(m + 4, mapOff);
	be32(m + 8, dataLen);
	be32(m + 12, mapLen);
	be16(m + 24, 28);		// the type list
	be16(m + 26, mapLen);		// the name list (empty, at the end)
	be16(m + 28, 0);		// one type
	memcpy(m + 30, "TEST", 4);
	be16(m + 34, 0);		// one resource
	be16(m + 36, 2 + 8);		// its reference list, after the count and the type entry
	be16(m + 38, 128);		// ID
	be16(m + 40, 0xFFFF);		// no name
	m[42] = 0;			// attributes
	m[43] = 0; m[44] = 0; m[45] = 0;	// data offset 0
	return mapOff + mapLen;
}

static int writeSidecar(const char* path)
{
	unsigned char fork[512], data[26 + 24 + 32 + 512];
	size_t forkLen = makeFork(fork);
	const unsigned char head[26 + 24] = {
		0x00, 0x05, 0x16, 0x07, 0x00, 0x02, 0x00, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2,
		0, 0, 0, 9, 0, 0, 0, 50, 0, 0, 0, 32,
		0, 0, 0, 2, 0, 0, 0, 82, 0, 0, 0, 0
	};
	int out;
	memset(data, 0, sizeof(data));
	memcpy(data, head, sizeof(head));
	be32(data + 26 + 12 + 8, forkLen);
	memcpy(data + 50, "DATALNC1", 8);
	memcpy(data + 82, fork, forkLen);
	out = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (out < 0 || write(out, data, 82 + forkLen) != (ssize_t) (82 + forkLen))
		return -1;
	close(out);
	return 0;
}

static void checkResource(short ref, const char* what)
{
	Handle h;
	UseResFile(ref);
	h = Get1Resource('TEST', 128);
	if (!h || GetHandleSize(h) != 5 || memcmp(*h, "hello", 5) != 0)
	{
		printf("FAIL: %s: the resource 'TEST' 128 is not there\n", what);
		g_failures++;
	}
}

int main(void)
{
#ifdef __LP64__
	printf("SKIP resource_manager_sidecar_only (32-bit only)\n");
	return 0;
#else
	char dir[] = "/tmp/rm_sidecar_only.XXXXXX";
	char path[300], side[300];
	FSRef dirRef;
	FSCatalogInfo catalog;
	Boolean isDirectory;
	FSSpec spec;
	short ref;
	struct stat st;

	CHECK(mkdtemp(dir) != NULL);
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, &isDirectory) == noErr && isDirectory);
	CHECK(FSGetCatalogInfo(&dirRef, kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);

	// FSpOpenResFile
	snprintf(side, sizeof(side), "%s/._first", dir);
	snprintf(path, sizeof(path), "%s/first", dir);
	CHECK(writeSidecar(side) == 0);
	CHECK(FSMakeFSSpec(-100, catalog.nodeID, "\pfirst", &spec) == noErr);
	ref = FSpOpenResFile(&spec, fsRdPerm);
	CHECK(ref > 0 && ResError() == noErr);
	if (ref > 0)
	{
		checkResource(ref, "FSpOpenResFile");
		CloseResFile(ref);
	}
	CHECK(stat(path, &st) == 0 && st.st_size == 0);

	// HOpenResFile
	snprintf(side, sizeof(side), "%s/._second", dir);
	snprintf(path, sizeof(path), "%s/second", dir);
	CHECK(writeSidecar(side) == 0);
	ref = HOpenResFile(-100, catalog.nodeID, "\psecond", fsRdPerm);
	CHECK(ref > 0 && ResError() == noErr);
	if (ref > 0)
	{
		checkResource(ref, "HOpenResFile");
		CloseResFile(ref);
	}
	CHECK(stat(path, &st) == 0 && st.st_size == 0);

	// OpenResFile: a name in the default directory
	snprintf(side, sizeof(side), "%s/._third", dir);
	snprintf(path, sizeof(path), "%s/third", dir);
	CHECK(writeSidecar(side) == 0);
	CHECK(HSetVol(NULL, -100, catalog.nodeID) == noErr);
	ref = OpenResFile("\pthird");
	CHECK(ref > 0 && ResError() == noErr);
	if (ref > 0)
	{
		checkResource(ref, "OpenResFile");
		CloseResFile(ref);
	}
	CHECK(stat(path, &st) == 0 && st.st_size == 0);

	// a name with no sidecar is not found
	ref = OpenResFile("\pfourth");
	CHECK(ref == -1 && ResError() == fnfErr);
	snprintf(path, sizeof(path), "%s/fourth", dir);
	CHECK(stat(path, &st) != 0);

	if (g_failures == 0)
		printf("PASS resource_manager_sidecar_only\n");
	return g_failures != 0;
#endif
}
