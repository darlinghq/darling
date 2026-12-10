// Copyright (C) 2026 Lubos Dolezel
//
// The System file resources that classic programs read from the resource chain and that Darling's Standard File Package
// goes with: DLOG -3999 (SFPutFile, putDlgID) and DLOG -4000 (SFGetFile, getDlgID) of Inside Macintosh: Files, "Standard
// File Package". GetResource finds them in a program that has no such resource, gives the same handle each time, and
// still prefers a resource of an open file.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void put16(unsigned char* p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void put32(unsigned char* p, unsigned v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static int get16(const unsigned char* p) { return (short) ((p[0] << 8) | p[1]); }

// A resource file with one resource: its data and its map, after the 256 byte header
static size_t oneResourceFile(unsigned char* out, const char* type, short id, const unsigned char* data, unsigned len)
{
	size_t dataOff = 256, mapOff = dataOff + 4 + len, p;

	memset(out, 0, mapOff + 64);
	put32(out + dataOff, len);
	memcpy(out + dataOff + 4, data, len);
	put32(out + 0, dataOff); put32(out + 4, mapOff); put32(out + 8, 4 + len); put32(out + 12, 50);
	p = mapOff;
	put16(out + p + 24, 28);              // offset of the type list
	put16(out + p + 26, 50);              // offset of the name list
	put16(out + p + 28, 0);               // one type
	memcpy(out + p + 30, type, 4);
	put16(out + p + 34, 0);               // one resource of the type
	put16(out + p + 36, 10);              // its reference list: 28 + 2 + 8 = 38 - 28
	put16(out + p + 38, id);
	put16(out + p + 40, 0xFFFF);          // no name
	put32(out + p + 42, 0);               // attributes and data offset
	return mapOff + 50;
}

int main(void)
{
	Handle put = GetResource('DLOG', -3999), get = GetResource('DLOG', -4000);

	CHECK(put != NULL && ResError() == noErr);
	CHECK(get != NULL && ResError() == noErr);
	if (put)
	{
		const unsigned char* d = (const unsigned char*) *put;

		CHECK(GetHandleSize(put) == 22);
		// boundsRect, procID dBoxProc, visible, goAway, refCon, the DITL ID, an empty title
		CHECK(get16(d) == 0 && get16(d + 2) == 0 && get16(d + 4) == 176 && get16(d + 6) == 348);
		CHECK(get16(d + 8) == 1 && d[10] == 1 && d[12] == 0 && get16(d + 16) == -3999 && d[18] == 0);
		CHECK(GetResource('DLOG', -3999) == put);
	}
	if (get)
	{
		const unsigned char* d = (const unsigned char*) *get;

		CHECK(GetHandleSize(get) == 22);
		CHECK(get16(d + 4) == 162 && get16(d + 6) == 348 && get16(d + 16) == -4000);
	}

	// What the System file would not have: other IDs and the item lists
	CHECK(GetResource('DLOG', -3998) == NULL && ResError() == resNotFound);
	CHECK(GetResource('DITL', -3999) == NULL && ResError() == resNotFound);
	CHECK(GetResource('DLOG', 0) == NULL && ResError() == resNotFound);
	// Get1Resource looks in the current file only, which is not the System file
	CHECK(Get1Resource('DLOG', -3999) == NULL || Get1Resource('DLOG', -3999) == put);

	// A resource of an open file with the same type and ID is the one that is found
	char path[] = "/tmp/carboncore_sysres.XXXXXX";
	int fd = mkstemp(path);
	unsigned char file[512], mine[4] = { 1, 2, 3, 4 };
	size_t n = oneResourceFile(file, "DLOG", -3999, mine, sizeof(mine));
	FSRef ref;
	ResFileRefNum refNum = 0;
	HFSUniStr255 fork;

	CHECK(fd >= 0 && write(fd, file, n) == (ssize_t) n);
	close(fd);
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	FSGetDataForkName(&fork);
	CHECK(FSOpenResourceFile(&ref, fork.length, fork.unicode, fsRdPerm, &refNum) == noErr);
	UseResFile(refNum);

	Handle own = GetResource('DLOG', -3999);

	CHECK(own != NULL && own != put && GetHandleSize(own) == 4 && memcmp(*own, mine, 4) == 0);
	CHECK(GetResource('DLOG', -4000) == get);
	CloseResFile(refNum);
	unlink(path);

	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
