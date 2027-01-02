// Copyright (C) 2026 Lubos Dolezel
//
// Saving a resource file (UpdateResFile, WriteResource) writes a valid resource fork. Resource Manager Reference: a resource that
// was removed is gone from the file, and a type that has no resources left is not in the file's type list, so saving after
// the last resource of a type was removed succeeds and the other types are intact when the file is opened again. The
// resChanged attribute only marks a resource whose data is to be written; it is not part of what the file keeps.
// The raw fork is read here to check the attributes byte of each reference list entry (Inside Macintosh: More Macintosh
// Toolbox, Resource Manager, "Resource File Format": a 12-byte entry holds the ID, the name offset, the attributes and the
// 3-byte data offset).
// 32-bit only (i386, ppc), like the HCreateResFile family it uses.
//   guest-cc.sh -a i386 -t 10.9 -o t resource_manager_save_fork.c -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static unsigned be16(const uint8_t* p) { return (unsigned) (p[0] << 8 | p[1]); }
static unsigned be32(const uint8_t* p) { return (unsigned) p[0] << 24 | (unsigned) p[1] << 16 | (unsigned) p[2] << 8 | p[3]; }

// the resource fork of the file: its extended attribute, or the file's own contents when the fork is kept there
static uint8_t* read_fork(const char* path, size_t* length)
{
	ssize_t size = getxattr(path, "com.apple.ResourceFork", NULL, 0, 0, 0);
	uint8_t* bytes = NULL;
	if (size > 0) {
		bytes = malloc((size_t) size);
		if (bytes != NULL && getxattr(path, "com.apple.ResourceFork", bytes, (size_t) size, 0, 0) != size) {
			free(bytes);
			return NULL;
		}
		*length = (size_t) size;
		return bytes;
	}
	FILE* f = fopen(path, "rb");
	if (f == NULL)
		return NULL;
	bytes = malloc(1 << 16);
	*length = bytes != NULL ? fread(bytes, 1, 1 << 16, f) : 0;
	fclose(f);
	return bytes;
}

// the number of resources in the fork's map, and how many of their attribute bytes have the given bits
static void count_attributes(const uint8_t* fork, size_t length, unsigned mask, int* resources, int* withMask)
{
	*resources = *withMask = 0;
	if (length < 28)
		return;
	unsigned map = be32(fork + 4);
	if ((size_t) map + 30 > length)
		return;
	unsigned typeList = map + be16(fork + map + 24);
	unsigned types = (be16(fork + typeList) + 1) & 0xFFFF;
	for (unsigned t = 0; t < types && typeList + 2 + 8 * (t + 1) <= length; t++) {
		const uint8_t* entry = fork + typeList + 2 + 8 * t;
		unsigned count = (be16(entry + 4) + 1) & 0xFFFF;
		unsigned refs = typeList + be16(entry + 6);
		for (unsigned i = 0; i < count && refs + 12 * (i + 1) <= length; i++) {
			(*resources)++;
			if (fork[refs + 12 * i + 4] & mask)
				(*withMask)++;
		}
	}
}

int main(void)
{
	char dir[] = "/tmp/resource_manager_save_fork.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	FSRef parent;
	FSCatalogInfo cat;
	CHECK(FSPathMakeRef((const UInt8*) dir, &parent, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&parent, kFSCatInfoNodeID | kFSCatInfoVolume, &cat, NULL, NULL, NULL) == noErr);
	Str255 fileName = { 4, 'r', 's', 'r', 'c' };
	HCreateResFile(cat.volume, (SInt32) cat.nodeID, fileName);
	CHECK(ResError() == noErr);
	ResFileRefNum refNum = HOpenResFile(cat.volume, (SInt32) cat.nodeID, fileName, fsRdWrPerm);
	CHECK(refNum != -1);
	UseResFile(refNum);

	Str255 noName = { 0 };
	Handle keep = NewHandle(4);
	Handle gone = NewHandle(2);
	CHECK(keep != NULL && gone != NULL);
	memcpy(*keep, "abcd", 4);
	memcpy(*gone, "xy", 2);
	AddResource(keep, 'KEEP', 128, noName);
	CHECK(ResError() == noErr);
	AddResource(gone, 'GONE', 1, noName);
	CHECK(ResError() == noErr);
	UpdateResFile(refNum);
	CHECK(ResError() == noErr);

	// the only resource of the type is removed
	RemoveResource(gone);
	CHECK(ResError() == noErr);
	UpdateResFile(refNum);
	CHECK(ResError() == noErr);
	WriteResource(keep);
	CHECK(ResError() == noErr);
	CloseResFile(refNum);
	CHECK(ResError() == noErr);

	char path[600];
	snprintf(path, sizeof(path), "%s/rsrc", dir);
	size_t length = 0;
	uint8_t* fork = read_fork(path, &length);
	CHECK(fork != NULL);
	if (fork != NULL) {
		int resources, changed;
		count_attributes(fork, length, resChanged, &resources, &changed);
		CHECK(resources == 1);
		CHECK(changed == 0);
		free(fork);
	}

	refNum = HOpenResFile(cat.volume, (SInt32) cat.nodeID, fileName, fsRdWrPerm);
	CHECK(refNum != -1);
	UseResFile(refNum);
	CHECK(Count1Types() == 1);
	Handle again = Get1Resource('KEEP', 128);
	CHECK(again != NULL && ResError() == noErr);
	CHECK(again != NULL && GetHandleSize(again) == 4 && memcmp(*again, "abcd", 4) == 0);
	CHECK(Get1Resource('GONE', 1) == NULL);
	CHECK(ResError() == resNotFound);
	CloseResFile(refNum);

	unlink(path);
	rmdir(dir);
	printf(g_failures == 0 ? "PASS\n" : "FAIL\n");
	return g_failures != 0;
}
