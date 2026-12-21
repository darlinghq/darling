// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of launcherLinkPrefixSystemDirs (src/startup/launcher-tmp.c): <prefix>/tmp and <prefix>/var, which a
// prefix made by an older launcher has as directories of its own, become links to private/tmp and private/var as on
// macOS, with their contents moved, or stay as they are when something cannot be moved. Run as an ordinary user
// in a directory it makes itself.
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

static void dir(const char* rel)
{
	char p[512];

	at(p, sizeof(p), rel);
	if (mkdir(p, 0755) != 0) { perror(p); exit(2); }
}

static void file(const char* rel, const char* content)
{
	char p[512];
	FILE* f;

	at(p, sizeof(p), rel);
	f = fopen(p, "w");
	if (!f) { perror(p); exit(2); }
	fputs(content, f);
	fclose(f);
}

static void link_(const char* target, const char* rel)
{
	char p[512];

	at(p, sizeof(p), rel);
	if (symlink(target, p) != 0) { perror(p); exit(2); }
}

static bool isLink(const char* rel, const char* target)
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

static bool isDir(const char* rel)
{
	char p[512];
	struct stat st;

	at(p, sizeof(p), rel);
	return lstat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool exists(const char* rel)
{
	char p[512];
	struct stat st;

	at(p, sizeof(p), rel);
	return lstat(p, &st) == 0;
}

static bool hasContent(const char* rel, const char* content)
{
	char p[512], got[256] = "";
	FILE* f;

	at(p, sizeof(p), rel);
	f = fopen(p, "r");
	if (!f)
		return false;
	if (!fgets(got, sizeof(got), f))
		got[0] = '\0';
	fclose(f);
	return strcmp(got, content) == 0;
}

static ino_t inode(const char* rel)
{
	char p[512];
	struct stat st;

	at(p, sizeof(p), rel);
	return lstat(p, &st) == 0 ? st.st_ino : 0;
}

static int removeEntry(const char* path, const struct stat* st, int flag, struct FTW* ftw)
{
	(void) st; (void) flag; (void) ftw;
	return remove(path);
}

int main(void)
{
	char p[512];

	snprintf(base, sizeof(base), "/tmp/darling-prefix-links-test.XXXXXX");
	if (!mkdtemp(base)) return 2;

	// an older prefix: tmp and var of their own, the empty directories a new one starts with
	dir("old");
	dir("old/private");
	dir("old/private/tmp");
	dir("old/private/var");
	dir("old/private/var/log");
	dir("old/tmp");
	dir("old/var");
	dir("old/var/run");
	dir("old/var/tmp");
	dir("old/var/log");
	at(p, sizeof(p), "old");
	CHECK(launcherLinkPrefixSystemDirs(p) == 2);
	CHECK(isLink("old/tmp", "private/tmp"));
	CHECK(isLink("old/var", "private/var"));
	CHECK(isDir("old/private/var/run") && isDir("old/private/var/tmp") && isDir("old/private/var/log"));
	CHECK(launcherLinkPrefixSystemDirs(p) == 0);        // a prefix that has the links is left alone
	CHECK(isLink("old/tmp", "private/tmp"));

	// contents move, directories merge, an equal link is dropped, the inodes stay
	dir("used");
	dir("used/private");
	dir("used/private/tmp");
	dir("used/private/var");
	dir("used/private/var/db");
	file("used/private/var/db/kept", "in private\n");
	link_("/usr/share/zoneinfo", "used/private/var/db/zone");
	dir("used/tmp");
	file("used/tmp/scratch", "temporary\n");
	dir("used/tmp/sub");
	file("used/tmp/sub/deep", "deeper\n");
	dir("used/var");
	dir("used/var/db");
	file("used/var/db/moved", "from var\n");
	link_("/usr/share/zoneinfo", "used/var/db/zone");
	dir("used/var/folders");
	file("used/var/folders/f", "folder\n");
	link_("target", "used/var/dangling");
	ino_t scratch = inode("used/tmp/scratch");
	ino_t moved = inode("used/var/db/moved");
	at(p, sizeof(p), "used");
	CHECK(launcherLinkPrefixSystemDirs(p) == 2);
	CHECK(isLink("used/tmp", "private/tmp") && isLink("used/var", "private/var"));
	CHECK(hasContent("used/private/tmp/scratch", "temporary\n") && inode("used/private/tmp/scratch") == scratch);
	CHECK(hasContent("used/private/tmp/sub/deep", "deeper\n"));
	CHECK(hasContent("used/private/var/db/moved", "from var\n") && inode("used/private/var/db/moved") == moved);
	CHECK(hasContent("used/private/var/db/kept", "in private\n"));
	CHECK(isLink("used/private/var/db/zone", "/usr/share/zoneinfo"));
	CHECK(hasContent("used/private/var/folders/f", "folder\n"));
	CHECK(isLink("used/private/var/dangling", "target"));
	CHECK(hasContent("used/var/folders/f", "folder\n"));     // and through the link

	// a name that both have, as files: nothing changes (here var conflicts, tmp is free to move)
	dir("clash");
	dir("clash/private");
	dir("clash/private/tmp");
	dir("clash/private/var");
	dir("clash/private/var/db");
	file("clash/private/var/db/same", "private\n");
	dir("clash/tmp");
	file("clash/tmp/a", "a\n");
	dir("clash/var");
	dir("clash/var/db");
	file("clash/var/db/first", "first\n");
	file("clash/var/db/same", "var\n");
	at(p, sizeof(p), "clash");
	CHECK(launcherLinkPrefixSystemDirs(p) == 1);
	CHECK(isLink("clash/tmp", "private/tmp") && hasContent("clash/private/tmp/a", "a\n"));
	CHECK(isDir("clash/var") && !isLink("clash/var", "private/var"));
	CHECK(hasContent("clash/var/db/first", "first\n") && hasContent("clash/var/db/same", "var\n"));
	CHECK(!exists("clash/private/var/db/first"));          // nothing was moved before the conflict was seen
	CHECK(hasContent("clash/private/var/db/same", "private\n"));

	// two links with different targets, a file where the other side has a directory
	dir("kinds");
	dir("kinds/private");
	dir("kinds/private/tmp");
	dir("kinds/private/var");
	link_("one", "kinds/private/tmp/l");
	dir("kinds/private/var/d");
	dir("kinds/tmp");
	link_("two", "kinds/tmp/l");
	dir("kinds/var");
	file("kinds/var/d", "file\n");
	at(p, sizeof(p), "kinds");
	CHECK(launcherLinkPrefixSystemDirs(p) == 0);
	CHECK(isDir("kinds/tmp") && isDir("kinds/var") && isLink("kinds/tmp/l", "two"));

	// a target that is itself a link (a prefix that links its tmp to the host's) is not touched, nor is a missing one
	dir("linked");
	dir("linked/private");
	link_("/Volumes/SystemRoot/tmp", "linked/private/tmp");
	dir("linked/tmp");
	file("linked/tmp/x", "x\n");
	dir("linked/var");
	at(p, sizeof(p), "linked");
	CHECK(launcherLinkPrefixSystemDirs(p) == 0);
	CHECK(isDir("linked/tmp") && hasContent("linked/tmp/x", "x\n") && isDir("linked/var"));

	// a prefix that links to outside: followed nowhere
	dir("outside");
	file("outside/o", "o\n");
	dir("evil");
	dir("evil/private");
	link_("../../outside", "evil/private/var");
	dir("evil/var");
	at(p, sizeof(p), "evil");
	CHECK(launcherLinkPrefixSystemDirs(p) == 0);
	CHECK(hasContent("outside/o", "o\n") && isDir("evil/var"));
	CHECK(launcherLinkPrefixSystemDirs("/nonexistent-prefix") == 0);

	chdir("/");
	nftw(base, removeEntry, 16, FTW_DEPTH | FTW_PHYS);
	if (g_failures == 0)
		printf("all passed\n");
	return g_failures != 0;
}
