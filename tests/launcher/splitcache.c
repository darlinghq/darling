// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the split shared cache export decision and the creation of the pre-rebased
// directory (src/startup/launcher-splitcache.c), run as an ordinary user in a directory it makes itself.
#define _XOPEN_SOURCE 700
#include <ftw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "launcher-splitcache.h"

static int g_failures = 0;

#define CHECK(cond) do { \
		if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } \
	} while (0)

static int removeEntry(const char* path, const struct stat* st, int flag, struct FTW* ftw) { (void) st; (void) flag; (void) ftw; return remove(path); }

static void put(const char* prefix, const char* rel, const char* what)
{
	char p[512];

	snprintf(p, sizeof(p), "%s%s", prefix, rel);
	if (strcmp(what, "dir") == 0) { mkdir(p, 0755); return; }
	if (symlink("/etc/hostname", p) != 0) { perror(p); exit(2); }
}

static void writeFile(const char* prefix, const char* rel, const unsigned char* data, size_t size)
{
	char p[512];
	FILE* f;

	snprintf(p, sizeof(p), "%s%s", prefix, rel);
	f = fopen(p, "w");
	if (!f) { perror(p); exit(2); }
	fwrite(data, 1, size, f);
	fclose(f);
}

// Synthetic cache files: only the fields launcher-splitcache.c reads. Offsets are those of
// dyld_cache_header in darling-dyld's dyld_cache_format.h.
static void setLe32(unsigned char* b, size_t off, uint32_t v) { for (int i = 0; i < 4; i++) b[off + i] = v >> (8 * i); }

#define SUBLEN 0x260
#define FULL 0x2d8

// A sub-cache: the header, one mapping that spans the file, cut to `size` bytes.
static void writeSub(const char* prefix, const char* rel, unsigned char uuid, size_t size)
{
	unsigned char b[SUBLEN] = { 0 };

	memcpy(b, "dyld_v1   arm64e", 16);
	memset(b + 0x58, uuid, 16);
	setLe32(b, 0x138, 0x228);
	setLe32(b, 0x13c, 1);
	setLe32(b, 0x228 + 8, SUBLEN);
	writeFile(prefix, rel, b, size < sizeof(b) ? size : sizeof(b));
}

// A main file listing the sub-caches ".01" and ".02.dylddata", cut to `size` bytes; `kind` damages it.
enum { VALID, NOT_SPLIT, NO_SUBS, TOO_MANY, TABLE_OUTSIDE, BAD_MAGIC, MAP_PAST_EOF };

static void writeMain(const char* prefix, const char* rel, int kind, size_t size)
{
	unsigned char b[FULL] = { 0 };
	const char* suffix[2] = { ".01", ".02.dylddata" };

	memcpy(b, kind == BAD_MAGIC ? "dyld_v0   arm64e" : "dyld_v1   arm64e", 16);
	setLe32(b, 0x10, kind == NOT_SPLIT ? 0x138 : 0x1c8);
	setLe32(b, 0x1c4, kind == NOT_SPLIT ? 0 : 1);
	setLe32(b, 0x188, kind == TABLE_OUTSIDE ? 0x7ffffff0 : 0x230);
	setLe32(b, 0x18c, kind == NO_SUBS ? 0 : kind == TOO_MANY ? 0xffffffffu : 2);
	setLe32(b, 0x138, 0x2a0);
	setLe32(b, 0x13c, 1);
	setLe32(b, 0x2a0 + 8, kind == MAP_PAST_EOF ? FULL + 1 : FULL);
	for (int i = 0; i < 2; i++)
	{
		memset(b + 0x230 + 56 * i, 0xa1 + i, 16);
		strcpy((char*) b + 0x230 + 56 * i + 24, suffix[i]);
	}
	writeFile(prefix, rel, b, size < sizeof(b) ? size : sizeof(b));
}

static void unlinkAt(const char* prefix, const char* rel) { char p[512]; snprintf(p, sizeof(p), "%s%s", prefix, rel); unlink(p); }

static mode_t modeOf(const char* prefix, const char* rel)
{
	char p[512];
	struct stat st;

	snprintf(p, sizeof(p), "%s/%s", prefix, rel);
	return stat(p, &st) == 0 ? (st.st_mode & 07777) : (mode_t) -1;
}

int main(void)
{
	char prefix[256];
	const char* base = getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp";
	char other[300];

	snprintf(prefix, sizeof(prefix), "%s/launcher-splitcache-test-XXXXXX", base);
	if (!mkdtemp(prefix)) { perror("mkdtemp"); return 2; }
	snprintf(other, sizeof(other), "%s-b", prefix);
	mkdir(other, 0755);
	const char* C = "/System/Library/dyld/dyld_shared_cache_arm64e";
	// No cache: no change.
	CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	put(prefix, "/System", "dir");
	put(prefix, "/System/Library", "dir");
	put(prefix, "/System/Library/dyld", "dir");
	CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);

	// Garbage, a truncated file and a link are not caches.
	writeFile(prefix, C, (const unsigned char*) "garbage", 7); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, VALID, 0x1c0); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	unlinkAt(prefix, C);
	put(prefix, C, "link");
	CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	unlinkAt(prefix, C);

	// A well-formed main file whose sub-caches are missing, or whose header is not the split layout.
	writeMain(prefix, C, VALID, FULL); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeSub(prefix, "/System/Library/dyld/dyld_shared_cache_arm64e.01", 0xa1, SUBLEN); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeSub(prefix, "/System/Library/dyld/dyld_shared_cache_arm64e.02.dylddata", 0xee, SUBLEN); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);   // wrong uuid
	writeMain(prefix, C, NOT_SPLIT, FULL); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, NO_SUBS, FULL); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, TOO_MANY, FULL); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, TABLE_OUTSIDE, FULL); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, VALID, FULL - 1); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);

	// Damaged files with the sub-caches in order.
	writeMain(prefix, C, VALID, FULL);
	writeSub(prefix, "/System/Library/dyld/dyld_shared_cache_arm64e.02.dylddata", 0xa2, SUBLEN);
	writeMain(prefix, C, BAD_MAGIC, FULL); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, MAP_PAST_EOF, FULL); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, VALID, 0x1c8); CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeMain(prefix, C, VALID, FULL);
	writeSub(prefix, "/System/Library/dyld/dyld_shared_cache_arm64e.02.dylddata", 0xa2, 0x228 + 10);
	CHECK(launcherSplitCacheDir(prefix, NULL) == NULL);
	writeSub(prefix, "/System/Library/dyld/dyld_shared_cache_arm64e.02.dylddata", 0xa2, SUBLEN);
	// Valid: exported, unless the user chose a value, empty included.
	CHECK(launcherSplitCacheDir(prefix, NULL) != NULL);
	CHECK(launcherSplitCacheDir(prefix, NULL) && strcmp(launcherSplitCacheDir(prefix, NULL), "/System/Library/dyld") == 0);
	CHECK(launcherSplitCacheDir(prefix, "") == NULL);
	CHECK(launcherSplitCacheDir(prefix, "/elsewhere") == NULL);

	// Another prefix without a cache stays unchanged.
	CHECK(launcherSplitCacheDir(other, NULL) == NULL);

	// The rebased directory is created 0700 and its new parents 0755, whatever the umask.
	umask(0002);
	CHECK(launcherSplitRebasedEnsure(prefix) == 0);
	CHECK(modeOf(prefix, LAUNCHER_SPLIT_REBASED_REL) == 0700);
	CHECK(modeOf(prefix, "private/var/db/dyld") == 0755);
	CHECK(modeOf(prefix, "private") == 0755);
	umask(0);
	CHECK(launcherSplitRebasedEnsure(prefix) == 0);
	CHECK(modeOf(prefix, LAUNCHER_SPLIT_REBASED_REL) == 0700);

	// An existing directory is left alone, its mode included.
	{
		char p[512];

		snprintf(p, sizeof(p), "%s/%s", prefix, LAUNCHER_SPLIT_REBASED_REL);
		chmod(p, 0755);
		CHECK(launcherSplitRebasedEnsure(prefix) == 0);
		CHECK(modeOf(prefix, LAUNCHER_SPLIT_REBASED_REL) == 0755);
	}

	// A failure is reported, not hidden: a file is where a directory is needed.
	writeFile(other, "/private", (const unsigned char*) "x", 1);
	CHECK(launcherSplitRebasedEnsure(other) != 0);

	nftw(prefix, removeEntry, 16, FTW_DEPTH | FTW_PHYS);
	nftw(other, removeEntry, 16, FTW_DEPTH | FTW_PHYS);
	if (g_failures == 0)
		printf("launcher splitcache: all checks passed\n");
	return g_failures == 0 ? 0 : 1;
}
