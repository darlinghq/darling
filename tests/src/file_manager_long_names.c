// Copyright (C) 2026 Lubos Dolezel
//
// The names that the old-style File Manager calls (32-bit Carbon) return into a Str31 buffer. An item name of up to 31 characters comes back as it
// is; a longer one is shortened to 31 characters as "<first characters>#<ID>" with the item's catalog node ID in upper-case hexadecimal (the form
// the File Manager of macOS 10.14.4 answers with), and no byte after the 32-byte buffer is written.
// quirk_long_names_are_shortened_with_the_id pins the shortened form (black-box observation, tier 2, see the QUIRK comment in FileManagerHFS.cpp).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __LP64__

int main(void)
{
	printf("PASS file_manager_long_names (no 64-bit API)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

struct nbuf { unsigned char name[32]; unsigned char guard[64]; };

static void nbuf_init(struct nbuf* b)
{
	memset(b->name, 0x55, sizeof(b->name));
	memset(b->guard, 0xA5, sizeof(b->guard));
}

static int guard_intact(const struct nbuf* b)
{
	unsigned i;

	for (i = 0; i < sizeof(b->guard); i++)
		if (b->guard[i] != 0xA5)
			return 0;
	return 1;
}

// the name that a call returned for the item whose host name is host and whose node ID is id
static int name_is_right(const struct nbuf* b, const char* host, unsigned id)
{
	char suffix[16], expected[40];
	size_t n = strlen(host);

	if (n <= 31)
		return b->name[0] == n && memcmp(b->name + 1, host, n) == 0;
	snprintf(suffix, sizeof(suffix), "#%X", id);
	memcpy(expected, host, 31 - strlen(suffix));
	strcpy(expected + 31 - strlen(suffix), suffix);
	return b->name[0] == 31 && memcmp(b->name + 1, expected, 31) == 0;
}

static const char* const kNames[] = {
	"abcdefghijklmnopqrstuvwxyz0123456789ABCD",     // 40 characters
	"abcdefghijklmnopqrstuvwxyz01234ZYXWVUTSRQP",   // the same first 31 characters
	"abcdefghijklmnopqrstuvwxyz01234",              // 31 characters: unchanged
	"abcdefghijklmnopqrstuvwxyz012345",             // 32 characters: shortened
	"short.txt",
};
#define NNAMES (sizeof(kNames) / sizeof(kNames[0]))

// the item whose host file has the node ID id (the files of the directory dir) and whose returned name is right for it
static const char* host_name_of(const char* dir, const struct nbuf* b, unsigned id, unsigned* which)
{
	size_t i;
	char path[256];
	struct stat st;

	for (i = 0; i < NNAMES; i++) {
		snprintf(path, sizeof(path), "%s/%s", dir, kNames[i]);
		if (stat(path, &st) != 0 || (unsigned) st.st_ino != id)
			continue;
		if (name_is_right(b, kNames[i], id)) {
			*which = (unsigned) i;
			return kNames[i];
		}
	}
	return NULL;
}

static void quirk_long_names_are_shortened_with_the_id(const char* dir)
{
	FSRef ref;
	FSCatalogInfo catalog;
	unsigned seen[NNAMES] = { 0 };
	int i;

	CHECK(FSPathMakeRef((const UInt8*) dir, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoVolume | kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);

	// PBGetCatInfo by index: every item once, its name right for its own ID
	for (i = 1; i <= (int) NNAMES; i++) {
		struct nbuf b;
		CInfoPBRec pb;
		unsigned which = 0;

		nbuf_init(&b);
		memset(&pb, 0, sizeof(pb));
		pb.hFileInfo.ioNamePtr = b.name;
		pb.hFileInfo.ioVRefNum = catalog.volume;
		pb.hFileInfo.ioDirID = (SInt32) catalog.nodeID;
		pb.hFileInfo.ioFDirIndex = i;
		CHECK(PBGetCatInfoSync(&pb) == noErr);
		CHECK(b.name[0] <= 31);
		CHECK(guard_intact(&b));
		CHECK(host_name_of(dir, &b, (unsigned) pb.hFileInfo.ioDirID, &which) != NULL);
		seen[which]++;

		// the same item by PBHGetFInfo
		{
			struct nbuf c;
			HParamBlockRec hp;

			nbuf_init(&c);
			memset(&hp, 0, sizeof(hp));
			hp.fileParam.ioNamePtr = c.name;
			hp.fileParam.ioVRefNum = catalog.volume;
			hp.fileParam.ioDirID = (SInt32) catalog.nodeID;
			hp.fileParam.ioFDirIndex = i;
			CHECK(PBHGetFInfoSync(&hp) == noErr);
			CHECK(guard_intact(&c));
			CHECK(c.name[0] == b.name[0] && memcmp(c.name, b.name, 1 + b.name[0]) == 0);
		}
	}
	for (i = 0; i < (int) NNAMES; i++)
		CHECK(seen[i] == 1);

	// the name of an open file with a long name
	{
		FSRef file;
		HFSUniStr255 fork;
		FSIORefNum refNum;
		struct nbuf b;
		FCBPBRec fcb;
		char path[256];
		struct stat st;

		snprintf(path, sizeof(path), "%s/%s", dir, kNames[0]);
		CHECK(stat(path, &st) == 0);
		CHECK(FSPathMakeRef((const UInt8*) path, &file, NULL) == noErr);
		CHECK(FSGetDataForkName(&fork) == noErr);
		CHECK(FSOpenFork(&file, fork.length, fork.unicode, fsRdPerm, &refNum) == noErr);
		nbuf_init(&b);
		memset(&fcb, 0, sizeof(fcb));
		fcb.ioNamePtr = b.name;
		fcb.ioRefNum = refNum;
		CHECK(PBGetFCBInfoSync(&fcb) == noErr);
		CHECK(guard_intact(&b));
		CHECK(name_is_right(&b, kNames[0], (unsigned) fcb.ioFCBFlNm));
		FSCloseFork(refNum);
	}
}

int main(void)
{
	char dir[] = "/tmp/file_manager_long_namesXXXXXX";
	char path[256];
	size_t i;
	FILE* f;

	if (!mkdtemp(dir))
		return 1;
	for (i = 0; i < NNAMES; i++) {
		snprintf(path, sizeof(path), "%s/%s", dir, kNames[i]);
		f = fopen(path, "w");
		if (!f)
			return 1;
		fputs("x", f);
		fclose(f);
	}

	quirk_long_names_are_shortened_with_the_id(dir);

	for (i = 0; i < NNAMES; i++) {
		snprintf(path, sizeof(path), "%s/%s", dir, kNames[i]);
		unlink(path);
	}
	rmdir(dir);
	if (g_failures) {
		printf("FAIL file_manager_long_names: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS file_manager_long_names\n");
	return 0;
}
#endif
