// Copyright (C) 2026 Lubos Dolezel
//
// FSOpenIterator with every kFSIterate* flavour on a volume root, an ordinary directory, a nested
// directory, a file and a removed item, with the FSGetCatalogInfoBulk results (item counts, error
// codes, depth), and the parameter block forms in 32-bit processes (where macOS has them).
// The expected values were observed on macOS 10.14.4 (i386 and x86_64), on the APFS startup volume and
// on a mounted HFS+ disk image (both gave the same results): vd-upstream/mac-probes/rl1207-host6/it1.c,
// it2.c. The QUIRK comment in FileManager.cpp (FSOpenIterator) names this test.
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;
static char g_root[256];

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_ERR(expr, expected) do { OSStatus e_ = (expr); if (e_ != (expected)) { printf("FAIL %d: %s returned %d, expected %d\n", __LINE__, #expr, (int) e_, (int) (expected)); g_failures++; } } while (0)

static void make(const char* name, int is_dir)
{
	char path[512];
	snprintf(path, sizeof(path), "%s/%s", g_root, name);
	if (is_dir) {
		CHECK(mkdir(path, 0755) == 0);
	} else {
		int fd = open(path, O_CREAT | O_WRONLY, 0644);
		CHECK(fd >= 0);
		if (fd >= 0)
			close(fd);
	}
}

static void ref_for(const char* name, FSRef* ref)
{
	char path[512];
	if (name)
		snprintf(path, sizeof(path), "%s/%s", g_root, name);
	else
		snprintf(path, sizeof(path), "%s", g_root);
	CHECK_ERR(FSPathMakeRef((const UInt8*) path, ref, NULL), noErr);
}

// Reads the whole iterator in steps of `step`; returns the number of items, the error that ended
// it and how many calls it took. The names are written as "name" or "name/" for directories.
static int drain(FSIterator it, ItemCount step, char names[][64], int max_names, OSErr* last, int* calls)
{
	int total = 0;
	*calls = 0;
	for (;;) {
		FSRef refs[128];
		FSCatalogInfo infos[128];
		HFSUniStr255 uni[128];
		ItemCount actual = 99;
		OSErr err = FSGetCatalogInfoBulk(it, step, &actual, NULL, kFSCatInfoNodeFlags, infos, refs, NULL, uni);
		(*calls)++;
		for (ItemCount i = 0; i < actual; i++) {
			if (total < max_names) {
				int n = uni[i].length < 60 ? uni[i].length : 60;
				for (int k = 0; k < n; k++)
					names[total][k] = (char) uni[i].unicode[k];
				names[total][n] = (infos[i].nodeFlags & kFSNodeIsDirectoryMask) ? '/' : 0;
				names[total][n + 1] = 0;
			}
			total++;
		}
		*last = err;
		if (err != noErr || actual == 0 || *calls > 1000)
			return total;
	}
}

static int has(char names[][64], int n, const char* name)
{
	for (int i = 0; i < n && i < 16; i++)
		if (strcmp(names[i], name) == 0)
			return 1;
	return 0;
}

static const OptionBits g_rejected[] = { 3, 4, 8, 0x80000000u, 0xFFFFFFFFu };

// A directory that is not a volume root: only flat (0) and delete (2) open; everything else, kFSIterateSubtree
// included, is errFSBadIteratorFlags and leaves the output untouched.
static void check_ordinary(const FSRef* dir, int expect_items, const char* expect_a, const char* expect_b, const char* absent_a, const char* absent_b)
{
	FSIterator it;
	const OptionBits ok_flags[] = { kFSIterateFlat, kFSIterateDelete };
	for (int f = 0; f < 2; f++) {
		static const ItemCount steps[] = { 1, 3, 100 };
		for (int s = 0; s < 3; s++) {
			it = NULL;
			CHECK_ERR(FSOpenIterator(dir, ok_flags[f], &it), noErr);
			CHECK(it != NULL);
			char names[16][64];
			OSErr last;
			int calls;
			int total = drain(it, steps[s], names, 16, &last, &calls);
			CHECK(total == expect_items);
			CHECK(last == errFSNoMoreItems);
			CHECK(has(names, total, expect_a) && has(names, total, expect_b));
			// nothing below the container is listed
			CHECK(!has(names, total, absent_a) && !has(names, total, absent_b));
			// the call that runs out of items carries them with the end; a batch that ends exactly on the last item needs one more call
			CHECK(calls == expect_items / (int) steps[s] + 1);
			CHECK_ERR(FSCloseIterator(it), noErr);
		}
	}
	const OptionBits bad[] = { kFSIterateSubtree, 3, 4, 8, 0x80000000u, 0xFFFFFFFFu };
	for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		it = (FSIterator) 1;
		CHECK_ERR(FSOpenIterator(dir, bad[i], &it), errFSBadIteratorFlags);
		CHECK(it == (FSIterator) 1);
	}
}

int main(void)
{
	setbuf(stdout, NULL);
	strcpy(g_root, "/tmp/fm_open_iterator_XXXXXX");
	if (!mkdtemp(g_root)) {
		printf("FAIL: mkdtemp\n");
		return 1;
	}
	char resolved[PATH_MAX];
	if (realpath(g_root, resolved) && strlen(resolved) < sizeof(g_root))
		strcpy(g_root, resolved);

	make("f1", 0);
	make("f2", 0);
	make("d1", 1);
	make("d1/f3", 0);
	make("d1/d2", 1);
	make("d1/d2/f4", 0);
	make("d1/d2/d3", 1);
	make("d1/d2/d3/f5", 0);
	make("empty", 1);

	FSRef scratch, nested, file, gone, volroot;
	ref_for(NULL, &scratch);
	ref_for("d1", &nested);
	ref_for("f1", &file);
	ref_for("empty", &gone);
	{
		char path[512];
		snprintf(path, sizeof(path), "%s/empty", g_root);
		CHECK(rmdir(path) == 0);
	}
	FSCatalogInfo info;
	CHECK_ERR(FSGetCatalogInfo(&scratch, kFSCatInfoVolume, &info, NULL, NULL, NULL), noErr);
	FSVolumeInfo vinfo;
	CHECK_ERR(FSGetVolumeInfo(info.volume, 0, NULL, kFSVolInfoNone, &vinfo, NULL, &volroot), noErr);

	// Ordinary directories: the scratch directory (3 entries) and the nested one (2).
	check_ordinary(&scratch, 3, "f1", "d1/", "f3", "d2/");
	check_ordinary(&nested, 2, "f3", "d2/", "f4", "d3/");

	// A file: not a folder for the accepted flags, a bad flag otherwise (the flags are checked first).
	FSIterator it;
	it = (FSIterator) 1;
	CHECK_ERR(FSOpenIterator(&file, kFSIterateFlat, &it), errFSNotAFolder);
	CHECK_ERR(FSOpenIterator(&file, kFSIterateDelete, &it), errFSNotAFolder);
	CHECK(it == (FSIterator) 1);
	CHECK_ERR(FSOpenIterator(&file, kFSIterateSubtree, &it), errFSBadIteratorFlags);
	CHECK_ERR(FSOpenIterator(&file, 3, &it), errFSBadIteratorFlags);
	CHECK(it == (FSIterator) 1);

	// A removed item: fnfErr for the accepted flags, a bad flag otherwise.
	CHECK_ERR(FSOpenIterator(&gone, kFSIterateFlat, &it), fnfErr);
	CHECK_ERR(FSOpenIterator(&gone, kFSIterateDelete, &it), fnfErr);
	CHECK_ERR(FSOpenIterator(&gone, kFSIterateSubtree, &it), errFSBadIteratorFlags);
	CHECK_ERR(FSOpenIterator(&gone, 3, &it), errFSBadIteratorFlags);
	CHECK(it == (FSIterator) 1);

	// The volume root: flat and delete list its entries; subtree alone opens too, but its
	// FSGetCatalogInfoBulk never returns anything.
	{
		const OptionBits flat_flags[] = { kFSIterateFlat, kFSIterateDelete };
		for (int f = 0; f < 2; f++) {
			it = NULL;
			CHECK_ERR(FSOpenIterator(&volroot, flat_flags[f], &it), noErr);
			char names[16][64];
			OSErr last;
			int calls;
			int total = drain(it, 100, names, 16, &last, &calls);
			CHECK(total > 0);
			CHECK(last == errFSNoMoreItems);
			CHECK_ERR(FSCloseIterator(it), noErr);
		}
		it = NULL;
		CHECK_ERR(FSOpenIterator(&volroot, kFSIterateSubtree, &it), noErr);
		CHECK(it != NULL);
		FSRef refs[4];
		FSCatalogInfo infos[4];
		ItemCount actual = 99;
		Boolean changed = 0;
		CHECK_ERR(FSGetCatalogInfoBulk(it, 4, &actual, &changed, kFSCatInfoNone, NULL, refs, NULL, NULL), errFSIteratorNotSupported);
		CHECK(actual == 0);
		CHECK(changed);
		actual = 99;
		changed = 0;
		CHECK_ERR(FSGetCatalogInfoBulk(it, 0, &actual, &changed, kFSCatInfoNone, NULL, refs, NULL, NULL), errFSIteratorNotSupported);
		CHECK(actual == 0 && changed);
		// the missing catalog info buffer is not looked at
		CHECK_ERR(FSGetCatalogInfoBulk(it, 4, &actual, &changed, kFSCatInfoNodeID, NULL, refs, NULL, NULL), errFSIteratorNotSupported);
		CHECK_ERR(FSGetCatalogInfoBulk(it, 4, &actual, &changed, kFSCatInfoNodeFlags, infos, refs, NULL, NULL), errFSIteratorNotSupported);
		CHECK_ERR(FSGetCatalogInfoBulk(it, 4, &actual, &changed, kFSCatInfoNone, NULL, refs, NULL, NULL), errFSIteratorNotSupported);
		CHECK_ERR(FSCloseIterator(it), noErr);
		for (unsigned i = 0; i < sizeof(g_rejected) / sizeof(g_rejected[0]); i++) {
			it = (FSIterator) 1;
			CHECK_ERR(FSOpenIterator(&volroot, g_rejected[i], &it), errFSBadIteratorFlags);
			CHECK(it == (FSIterator) 1);
		}
	}

	// A flat iterator reports no change and an exhausted one reports the end every time.
	{
		it = NULL;
		CHECK_ERR(FSOpenIterator(&nested, kFSIterateFlat, &it), noErr);
		ItemCount actual = 99;
		Boolean changed = 77;
		CHECK_ERR(FSGetCatalogInfoBulk(it, 5, &actual, &changed, kFSCatInfoNone, NULL, NULL, NULL, NULL), errFSNoMoreItems);
		CHECK(actual == 2 && !changed);
		for (int i = 0; i < 2; i++) {
			actual = 99;
			changed = 77;
			CHECK_ERR(FSGetCatalogInfoBulk(it, 5, &actual, &changed, kFSCatInfoNone, NULL, NULL, NULL, NULL), errFSNoMoreItems);
			CHECK(actual == 0 && !changed);
		}
		CHECK_ERR(FSCloseIterator(it), noErr);
	}

#ifdef __i386__
	// The parameter block calls give the same answers and report them in ioResult.
	{
		FSCatalogBulkParam pb;
		memset(&pb, 0, sizeof(pb));
		pb.container = &nested;
		pb.iteratorFlags = kFSIterateSubtree;
		CHECK_ERR(PBOpenIteratorSync(&pb), errFSBadIteratorFlags);
		CHECK(pb.ioResult == errFSBadIteratorFlags && pb.iterator == NULL);

		memset(&pb, 0, sizeof(pb));
		pb.container = &volroot;
		pb.iteratorFlags = kFSIterateSubtree;
		CHECK_ERR(PBOpenIteratorSync(&pb), noErr);
		CHECK(pb.ioResult == noErr && pb.iterator != NULL);
		FSRef refs[16];
		pb.maximumItems = 16;
		pb.whichInfo = kFSCatInfoNone;
		pb.refs = refs;
		CHECK_ERR(PBGetCatalogInfoBulkSync(&pb), errFSIteratorNotSupported);
		CHECK(pb.ioResult == errFSIteratorNotSupported);
		CHECK_ERR(PBCloseIteratorSync(&pb), noErr);

		memset(&pb, 0, sizeof(pb));
		pb.container = &nested;
		pb.iteratorFlags = kFSIterateFlat;
		CHECK_ERR(PBOpenIteratorSync(&pb), noErr);
		pb.maximumItems = 16;
		pb.whichInfo = kFSCatInfoNone;
		pb.refs = refs;
		CHECK_ERR(PBGetCatalogInfoBulkSync(&pb), errFSNoMoreItems);
		CHECK(pb.actualItems == 2);
		CHECK_ERR(PBCloseIteratorSync(&pb), noErr);
	}
#endif

	char cmd[300];
	snprintf(cmd, sizeof(cmd), "rm -rf '%s'", g_root);
	if (system(cmd) != 0)
		printf("note: could not remove %s\n", g_root);

	if (g_failures == 0)
		printf("PASS\n");
	else
		printf("%d failure(s)\n", g_failures);
	return g_failures ? 1 : 0;
}
