// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the temporary directory choice and the link in the prefix
// (src/startup/launcher-tmp.c), run as an ordinary user in a directory it makes itself.
#define _XOPEN_SOURCE 700
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "launcher-tmp.h"

static int g_failures = 0;
static char base[256];

#define CHECK(cond) do { \
		if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } \
	} while (0)

static void at(char* out, size_t size, const char* rel) { snprintf(out, size, "%s/%s", base, rel); }

static void dir(const char* rel, mode_t mode)
{
	char p[512];

	at(p, sizeof(p), rel);
	if (mkdir(p, mode) != 0) { perror(p); exit(2); }
	chmod(p, mode);
}

static void link_(const char* target, const char* rel)
{
	char p[512];

	at(p, sizeof(p), rel);
	if (symlink(target, p) != 0) { perror(p); exit(2); }
}

static int removeEntry(const char* path, const struct stat* st, int flag, struct FTW* ftw)
{
	(void) st; (void) flag; (void) ftw;
	return remove(path);
}

static bool linkIs(const char* rel, const char* target)
{
	char p[512], got[512];
	ssize_t n;

	at(p, sizeof(p), rel);
	n = readlink(p, got, sizeof(got) - 1);
	if (n < 0)
		return false;
	got[n] = '\0';
	return strcmp(got, target) == 0;
}

int main(void)
{
	uid_t me = getuid();
	char cache[512], other[512], viaLink[512], writable[512], prefix[512], expected[600], file[512];
	struct stat st;

	snprintf(base, sizeof(base), "/tmp/darling-tmp-test.XXXXXX");
	if (!mkdtemp(base)) return 2;

	dir("cache", 0700);
	dir("shared", 0777);
	dir("grp", 0770);
	dir("prefix", 0700);
	dir("prefix/private", 0755);
	dir("prefix/private/tmp", 0755);
	link_("cache", "viacache");
	at(cache, sizeof(cache), "cache");
	at(writable, sizeof(writable), "shared");
	at(viaLink, sizeof(viaLink), "viacache");
	at(prefix, sizeof(prefix), "prefix");

	// acceptance
	CHECK(launcherTmpDirAcceptable(cache, me));
	CHECK(!launcherTmpDirAcceptable(cache, me + 1));          // not the user's
	CHECK(!launcherTmpDirAcceptable(writable, me));           // writable by others
	at(other, sizeof(other), "grp");
	CHECK(!launcherTmpDirAcceptable(other, me));              // writable by the group
	CHECK(!launcherTmpDirAcceptable(viaLink, me));            // a link as the last component is not followed
	CHECK(!launcherTmpDirAcceptable("relative", me));
	CHECK(!launcherTmpDirAcceptable("/tmp/../etc", me));
	CHECK(!launcherTmpDirAcceptable("/nonexistent-dir", me));
	CHECK(!launcherTmpDirAcceptable(NULL, me));
	CHECK(!launcherTmpDirAcceptable("", me));
	at(file, sizeof(file), "prefix/private");
	CHECK(launcherTmpDirAcceptable(file, me));
	CHECK(!launcherTmpDirAcceptable("/proc/self/exe", me));   // not a directory
	CHECK(!launcherTmpDirAcceptable("/", me) || me == 0);     // root's, writable by nobody else, only the user 0 may use it

	// choice: TMPDIR first, then the build default, else none
	CHECK(launcherChooseTmpDir(cache, NULL, me) == cache);
	CHECK(launcherChooseTmpDir(writable, cache, me) == cache);
	CHECK(launcherChooseTmpDir(NULL, cache, me) == cache);
	CHECK(launcherChooseTmpDir(NULL, "", me) == NULL);
	CHECK(launcherChooseTmpDir(writable, writable, me) == NULL);
	CHECK(launcherChooseTmpDir("/tmp/../etc", NULL, me) == NULL);

	// the link: an empty directory becomes the link
	snprintf(expected, sizeof(expected), "/Volumes/SystemRoot%s", cache);
	CHECK(launcherLinkPrefixTmp(prefix, cache));
	CHECK(linkIs("prefix/private/tmp", expected));
	// again, with the same target, and with another one
	CHECK(launcherLinkPrefixTmp(prefix, cache));
	CHECK(linkIs("prefix/private/tmp", expected));
	snprintf(expected, sizeof(expected), "/Volumes/SystemRoot%s", prefix);
	CHECK(launcherLinkPrefixTmp(prefix, prefix));
	CHECK(linkIs("prefix/private/tmp", expected));

	// a directory with contents, or a file, is left alone
	{
		char p[512];

		at(p, sizeof(p), "prefix/private/tmp");
		unlink(p);
		dir("prefix/private/tmp", 0755);
		at(p, sizeof(p), "prefix/private/tmp/keep");
		fclose(fopen(p, "w"));
		CHECK(!launcherLinkPrefixTmp(prefix, cache));
		CHECK(stat(p, &st) == 0);
		unlink(p);
	}

	// a link in place of "private" is not followed (the outside directory stays untouched)
	{
		char p[512];

		dir("prefix2", 0700);
		dir("outside", 0700);
		link_("../outside", "prefix2/private");
		at(p, sizeof(p), "prefix2");
		CHECK(!launcherLinkPrefixTmp(p, cache));
		at(p, sizeof(p), "outside/tmp");
		CHECK(lstat(p, &st) != 0);
	}

	// a prefix without private, and an unacceptable directory name
	dir("prefix3", 0700);
	at(file, sizeof(file), "prefix3");
	CHECK(!launcherLinkPrefixTmp(file, cache));
	CHECK(!launcherLinkPrefixTmp(prefix, "relative"));

	// Fresh NonRoot setup precedes the server's copy of the lower tree.
	{
		char p[512];
		dir("fresh", 0700);
		dir("fresh/private", 0755);
		dir("fresh/private/var", 0755);
		at(p, sizeof(p), "fresh");
		CHECK(launcherCreateCopyTmpDirs(p));
		CHECK(launcherEnsureSharedTmpModes(p, me) == 2);
		const char* const dirs[] = { "fresh/private/tmp", "fresh/private/var/tmp" };
		for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
			at(p, sizeof(p), dirs[i]);
			CHECK(lstat(p, &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == me && (st.st_mode & 07777) == 01777);
		}
		dir("redirect", 0700);
		dir("redirect/private", 0755);
		link_("../../outside", "redirect/private/var");
		at(p, sizeof(p), "redirect");
		CHECK(!launcherCreateCopyTmpDirs(p));
		at(p, sizeof(p), "linky-leaf");
		dir("linky-leaf", 0700);
		dir("linky-leaf/private", 0755);
		dir("linky-leaf/private/var", 0755);
		link_("../../outside", "linky-leaf/private/tmp");
		CHECK(!launcherCreateCopyTmpDirs(p));
		CHECK(linkIs("linky-leaf/private/tmp", "../../outside"));
		at(p, sizeof(p), "outside/tmp");
		CHECK(lstat(p, &st) != 0);
	}

	// the shared temporary directories of a prefix made with 0755 are set to 01777 (sticky, world-writable)
	{
		char p[512];

		dir("sticky", 0700);
		dir("sticky/private", 0755);
		dir("sticky/private/tmp", 0755);
		dir("sticky/private/var", 0755);
		dir("sticky/var", 0755);
		dir("sticky/var/tmp", 0755);
		at(p, sizeof(p), "sticky");
		CHECK(launcherEnsureSharedTmpModes(p, me) == 2);       // private/var/tmp does not exist
		at(p, sizeof(p), "sticky/private/tmp");
		CHECK(stat(p, &st) == 0 && (st.st_mode & 07777) == 01777);
		at(p, sizeof(p), "sticky/var/tmp");
		CHECK(stat(p, &st) == 0 && (st.st_mode & 07777) == 01777);
		at(p, sizeof(p), "sticky/private");
		CHECK(stat(p, &st) == 0 && (st.st_mode & 07777) == 0755);  // nothing else is touched
		at(p, sizeof(p), "sticky");
		CHECK(launcherEnsureSharedTmpModes(p, me) == 0);       // already right
		CHECK(launcherEnsureSharedTmpModes(p, me + 1) == 0);   // not the user's: left alone
		dir("sticky/private/var/tmp", 0755);
		CHECK(launcherEnsureSharedTmpModes(p, me) == 1);
		at(p, sizeof(p), "sticky/private/var/tmp");
		CHECK(stat(p, &st) == 0 && (st.st_mode & 07777) == 01777);

		// links are not followed: a link as tmp, and a link in place of private
		dir("linky", 0700);
		dir("linky/private", 0755);
		link_("../../outside", "linky/private/tmp");
		link_("../outside", "linky/var");
		at(p, sizeof(p), "linky");
		CHECK(launcherEnsureSharedTmpModes(p, me) == 0);
		at(p, sizeof(p), "outside");
		CHECK(stat(p, &st) == 0 && (st.st_mode & 07777) == 0700);
		CHECK(launcherEnsureSharedTmpModes("/nonexistent-prefix", me) == 0);
	}

	chdir("/");
	nftw(base, removeEntry, 16, FTW_DEPTH | FTW_PHYS);
	if (g_failures == 0)
		printf("all passed\n");
	return g_failures != 0;
}
