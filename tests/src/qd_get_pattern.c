// Copyright (C) 2026 Lubos Dolezel
//
// GetPattern and GetIndPattern read the patterns of the resources of the classic interface: GetPattern the 8 bytes of a 'PAT '
// resource (a handle to the pattern, as GetResource gives it), GetIndPattern one pattern of a 'PAT#' list (a count word and the
// patterns). Reference: Inside Macintosh: Imaging With QuickDraw, Patterns. 32-bit only (i386, ppc).
//   guest-cc.sh -a i386 -t 10.9 -o t qd_get_pattern.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef __LP64__

static int failures = 0;
static const unsigned char noname[] = {0};  // an empty Pascal string

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	char dir[] = "/tmp/qd_get_pattern.XXXXXX";
	if (!mkdtemp(dir)) return 2;
	FSRef parent;
	FSCatalogInfo cat;
	if (FSPathMakeRef((const UInt8*) dir, &parent, NULL) != noErr) return 2;
	if (FSGetCatalogInfo(&parent, kFSCatInfoNodeID | kFSCatInfoVolume, &cat, NULL, NULL, NULL) != noErr) return 2;
	Str255 fileName = { 4, 'r', 's', 'r', 'c' };
	HCreateResFile(cat.volume, (SInt32) cat.nodeID, fileName);
	if (ResError() != noErr) return 2;
	ResFileRefNum ref = HOpenResFile(cat.volume, (SInt32) cat.nodeID, fileName, fsRdWrPerm);
	if (ref == -1) return 2;
	UseResFile(ref);

	const unsigned char pat[8] = {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55};
	Handle h = NewHandle(8);
	memcpy(*h, pat, 8);
	AddResource(h, 'PAT ', 128, noname);
	// the list: a count of 3 and three patterns, each of eight equal bytes (1, 2, 3)
	Handle list = NewHandle(2 + 24);
	unsigned char* b = (unsigned char*) *list;
	b[0] = 0; b[1] = 3;
	for (int i = 0; i < 3; i++) memset(b + 2 + 8 * i, i + 1, 8);
	AddResource(list, 'PAT#', 129, noname);
	UpdateResFile(ref);

	PatHandle p = GetPattern(128);
	expect("GetPattern finds the resource", p != NULL && *p != NULL);
	expect("GetPattern has the 8 bytes", p && memcmp(*p, pat, 8) == 0);
	expect("GetPattern of an ID with no resource is NULL and ResError is noErr, as after GetResource", GetPattern(999) == NULL && ResError() == noErr);

	Pattern got;
	memset(&got, 0, sizeof got);
	GetIndPattern(&got, 129, 2);
	unsigned char two[8];
	memset(two, 2, 8);
	expect("GetIndPattern gives the pattern at the index", memcmp(&got, two, 8) == 0);
	GetIndPattern(&got, 129, 3);
	memset(two, 3, 8);
	expect("the last pattern of the list", memcmp(&got, two, 8) == 0);
	GetIndPattern(&got, 129, 4);
	expect("an index past the count leaves the pattern alone", memcmp(&got, two, 8) == 0);
	GetIndPattern(&got, 129, 0);
	expect("index 0 leaves it alone", memcmp(&got, two, 8) == 0);
	GetIndPattern(&got, 777, 1);
	expect("a missing list leaves it alone, ResError noErr as after GetResource", memcmp(&got, two, 8) == 0 && ResError() == noErr);
	GetIndPattern(NULL, 129, 1);

	CloseResFile(ref);
	char path[256];
	snprintf(path, sizeof path, "%s/rsrc", dir);
	unlink(path);
	rmdir(dir);
	printf(failures ? "FAIL qd_get_pattern\n" : "PASS qd_get_pattern\n");
	return failures != 0;
}

#else
int main(void) { printf("PASS qd_get_pattern (64-bit: skipped)\n"); return 0; }
#endif
