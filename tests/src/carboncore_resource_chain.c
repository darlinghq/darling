// Copyright (C) 2026 Lubos Dolezel
//
// The resource chain: the open resource files are searched topmost first, and GetTopResourceFile, GetNextResourceFile,
// InsertResourceFile, DetachResourceFile and FSResourceFileAlreadyOpen read and change its order. (Resource Manager
// Reference: GetTopResourceFile, GetNextResourceFile, InsertResourceFile, DetachResourceFile,
// FSResourceFileAlreadyOpen.)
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

static ResFileRefNum top(void)
{
	ResFileRefNum t = -2;
	OSErr e = GetTopResourceFile(&t);
	return e == noErr ? t : kResFileNotOpened;
}

static ResFileRefNum next(ResFileRefNum cur)
{
	ResFileRefNum n = -2;
	OSErr e = GetNextResourceFile(cur, &n);
	return e == noErr ? n : -2;
}

int main(void)
{
	char dir[] = "/tmp/resourcechain.XXXXXX";
	if (!mkdtemp(dir)) return 1;
	char pa[256], pb[256], pc[256];
	snprintf(pa, sizeof(pa), "%s/a.rsrc", dir);
	snprintf(pb, sizeof(pb), "%s/b.rsrc", dir);
	snprintf(pc, sizeof(pc), "%s/c.rsrc", dir);
	unsigned char file[1024];
	const char *paths[3] = { pa, pb, pc };
	const char *texts[3] = { "from a", "from b", "from c" };
	for (int i = 0; i < 3; i++)
	{
		FILE *f = fopen(paths[i], "wb");
		size_t len = resource_file(file, texts[i]);
		fwrite(file, 1, len, f); fclose(f);
	}

	ResFileRefNum base = top(); // kResFileNotOpened when no file is open yet
	ResFileRefNum ra = open_data_fork(pa), rb = open_data_fork(pb);
	CHECK(ra > 0 && rb > 0 && ra != rb);

	// A newly opened file is on top of the chain, and the chain is searched from the top.
	CHECK(top() == rb);
	CHECK(next(rb) == ra);
	CHECK(text_is(GetResource('TEST', 128), "from b"));
	CHECK(CountResources('TEST') == 2);

	// The end of the chain is a success that reports no file.
	ResFileRefNum last = ra;
	for (ResFileRefNum n = next(ra); n > 0; n = next(n)) last = n;
	ResFileRefNum end = -2;
	CHECK(GetNextResourceFile(last, &end) == noErr);
	CHECK(end == 0);

	// A file that is not in the chain is an error, and the result is 0 (callers that walk the chain without looking
	// at the error rely on it to stop).
	ResFileRefNum junk = -2;
	CHECK(GetNextResourceFile(12345, &junk) == resFNotFound);
	CHECK(junk == 0);

	// Inserting a file already in the chain moves it.
	CHECK(InsertResourceFile(ra, kRsrcChainAboveAllMaps) == noErr);
	CHECK(top() == ra);
	CHECK(next(ra) == rb);
	CHECK(text_is(GetResource('TEST', 128), "from a"));
	CHECK(InsertResourceFile(rb, kRsrcChainAboveAllMaps) == noErr);
	CHECK(top() == rb);
	CHECK(next(rb) == ra);
	CHECK(text_is(GetResource('TEST', 128), "from b"));
	CHECK(InsertResourceFile(12345, kRsrcChainAboveAllMaps) == resFNotFound);

	// The locations relative to the application's resource map need that map, which this program has not got.
	CHECK(InsertResourceFile(ra, kRsrcChainBelowApplicationMap) == resFNotFound);
	CHECK(InsertResourceFile(ra, kRsrcChainAboveApplicationMap) == resFNotFound);
	CHECK(top() == rb);
	CHECK(next(rb) == ra);

	// A detached file is still open but is not searched.
	CHECK(DetachResourceFile(rb) == noErr);
	CHECK(DetachResourceFile(rb) == resFNotFound);
	CHECK(DetachResourceFile(12345) == resFNotFound);
	CHECK(top() != rb);
	CHECK(text_is(GetResource('TEST', 128), "from a"));
	FSRef refB;
	CHECK(FSPathMakeRef((const UInt8 *) pb, &refB, NULL) == noErr);
	Boolean inChain = true;
	ResFileRefNum found = -2;
	CHECK(FSResourceFileAlreadyOpen(&refB, &inChain, &found));
	CHECK(!inChain && found == rb);

	// Inserting it again puts it back into the chain.
	CHECK(InsertResourceFile(rb, kRsrcChainAboveAllMaps) == noErr);
	CHECK(FSResourceFileAlreadyOpen(&refB, &inChain, &found));
	CHECK(inChain && found == rb);
	CHECK(top() == rb);

	// A file that is not open
	FSRef refC;
	CHECK(FSPathMakeRef((const UInt8 *) pc, &refC, NULL) == noErr);
	CHECK(!FSResourceFileAlreadyOpen(&refC, &inChain, &found));
	CHECK(found == kResFileNotOpened);

	// An unknown location is a parameter error. (The Resource Manager also refuses kRsrcChainBelowSystemMap, which the
	// reference lists, with paramErr; it then no longer knows the file, so the file is not used after this.)
	ResFileRefNum rc = open_data_fork(pc);
	CHECK(rc > 0);
	CHECK(InsertResourceFile(rc, 99) == paramErr);
	ResFileRefNum rd = open_data_fork(pc);
	CHECK(rd > 0 && InsertResourceFile(rd, kRsrcChainBelowSystemMap) == paramErr);

	CloseResFile(ra);
	CloseResFile(rb);
	if (rc > 0) CloseResFile(rc);
	if (rd > 0) CloseResFile(rd);
	CHECK(top() == base);
	{
		ResFileRefNum t = 7;
		OSErr e = GetTopResourceFile(&t);
		CHECK(base != kResFileNotOpened || (e == resFNotFound && t == 0));
	}

	for (int i = 0; i < 3; i++) unlink(paths[i]);
	rmdir(dir);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
