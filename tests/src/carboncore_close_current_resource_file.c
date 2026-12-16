// Copyright (C) 2026 Lubos Dolezel
//
// CloseResFile of the current resource file: the next file of the chain (the one opened before it) becomes current,
// and when no file is left the current file is the one reported before any test file was opened. Closing a file that
// is not current leaves the current file alone. Observed on macOS 10.14.4 (i386): opening A, B, C then closing C and B
// reports B and A as current; with E current, closing F then A keeps E; closing the last open file reports none (-1).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void put32(unsigned char *p, unsigned v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void put16(unsigned char *p, unsigned v) { p[0] = v >> 8; p[1] = v; }

// A resource file with one 'TEST' 128 resource holding `text`: header, 240 reserved bytes, data, map.
static size_t resource_file(unsigned char *out, const char *text)
{
	size_t n = strlen(text), dataLen = 4 + n, mapOff = 256 + dataLen, mapLen = 16 + 4 + 2 + 2 + 2 + 2 + 2 + 8 + 12;
	memset(out, 0, mapOff + mapLen);
	put32(out, 256); put32(out + 4, mapOff); put32(out + 8, dataLen); put32(out + 12, mapLen);
	put32(out + 256, n); memcpy(out + 260, text, n);
	unsigned char *m = out + mapOff;
	memcpy(m, out, 16);
	put16(m + 24, 28); put16(m + 26, mapLen);
	put16(m + 28, 0);
	memcpy(m + 30, "TEST", 4); put16(m + 34, 0); put16(m + 36, 2 + 8);
	put16(m + 38, 128); put16(m + 40, 0xFFFF);
	return mapOff + mapLen;
}

static int text_is(Handle h, const char *want)
{
	size_t n = strlen(want);
	return h && *h && (size_t) GetHandleSize(h) == n && memcmp(*h, want, n) == 0;
}

static ResFileRefNum open_data_fork(const char *path)
{
	FSRef ref;
	HFSUniStr255 fork;
	ResFileRefNum rn = kResFileNotOpened;

	if (FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr) return kResFileNotOpened;
	FSGetDataForkName(&fork);
	if (FSOpenResourceFile(&ref, fork.length, fork.unicode, fsRdPerm, &rn) != noErr) return kResFileNotOpened;
	return rn;
}


int main(void)
{
	char dir[] = "/tmp/closecurrentresfile.XXXXXX";
	if (!mkdtemp(dir)) return 1;
	const char *names[5] = { "a", "b", "c", "e", "f" };
	char paths[5][256];
	unsigned char file[1024];
	for (int i = 0; i < 5; i++)
	{
		snprintf(paths[i], sizeof(paths[i]), "%s/%s.rsrc", dir, names[i]);
		FILE *f = fopen(paths[i], "wb");
		size_t len = resource_file(file, names[i]);
		fwrite(file, 1, len, f); fclose(f);
	}

	ResFileRefNum base = CurResFile();
	ResFileRefNum a = open_data_fork(paths[0]), b = open_data_fork(paths[1]), c = open_data_fork(paths[2]);
	CHECK(a > 0 && b > 0 && c > 0);
	UseResFile(c);
	CHECK(CurResFile() == c);

	// Closing the current file makes the next one of the chain (opened before it) current.
	CloseResFile(c);
	CHECK(CurResFile() == b);
	CHECK(text_is(Get1Resource('TEST', 128), "b"));
	CloseResFile(b);
	CHECK(CurResFile() == a);

	// Closing a file that is not current leaves the current file alone.
	UseResFile(a);
	ResFileRefNum e = open_data_fork(paths[3]), f = open_data_fork(paths[4]);
	CHECK(e > 0 && f > 0);
	UseResFile(e);
	CloseResFile(f);
	CHECK(CurResFile() == e);
	CloseResFile(a);
	CHECK(CurResFile() == e);

	// With no other test file left, the current file falls back to what it was before.
	CloseResFile(e);
	CHECK(CurResFile() == base);

	for (int i = 0; i < 5; i++) unlink(paths[i]);
	rmdir(dir);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
