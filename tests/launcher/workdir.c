// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of removing a prefix's overlay work directory (src/startup/launcher-workdir.c), run as
// an ordinary user in a directory it makes itself. The root step is checked for what it refuses: a
// "private" directory that is not root's is left to the user. What the root step removes is checked with
// the test's own uid standing in for root (launcherEmptyWorkdirOf()): only overlayfs's and darlingserver's
// directories, never the contents of some other directory of root's renamed to "<something>.workdir".
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "launcher-workdir.h"

static int g_failures = 0;
static char base[256];

#define CHECK(cond) do { \
		if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } \
	} while (0)

static void at(char* out, size_t size, const char* rel) { snprintf(out, size, "%s/%s", base, rel); }

// made 0700 so that what goes in it can be made; mode() sets its final mode
static void dir(const char* rel)
{
	char p[512];

	at(p, sizeof(p), rel);
	if (mkdir(p, 0700) != 0) { perror(p); exit(2); }
}

static void file(const char* rel)
{
	char p[512];
	int fd;

	at(p, sizeof(p), rel);
	fd = open(p, O_CREAT | O_WRONLY, 0600);
	if (fd < 0) { perror(p); exit(2); }
	close(fd);
}

static void mode(const char* rel, mode_t m)
{
	char p[512];

	at(p, sizeof(p), rel);
	chmod(p, m);
}

static bool exists(const char* rel)
{
	char p[512];
	struct stat st;

	at(p, sizeof(p), rel);
	return lstat(p, &st) == 0;
}

static int openAndEmpty(const char* prefixRel, bool* opened)
{
	char p[512], name[512];
	int parentFd, workFd, error;
	struct stat st;

	at(p, sizeof(p), prefixRel);
	*opened = false;
	error = launcherOpenWorkdir(p, getuid(), &parentFd, &workFd, name, sizeof(name), &st);
	if (error != 0)
		return error;
	*opened = true;
	error = launcherEmptyWorkdir(workFd, &st, getuid());
	close(workFd);
	if (error == 0)
		error = launcherRemoveTree(parentFd, name);
	close(parentFd);
	return error;
}

static int emptyAs(const char* rel, uid_t uid, uid_t owner)
{
	char p[512];
	struct stat st;
	int fd, error;

	at(p, sizeof(p), rel);
	fd = open(p, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
	if (fd < 0 || fstat(fd, &st) != 0) { perror(p); exit(2); }
	error = launcherEmptyWorkdirOf(fd, &st, uid, owner);
	close(fd);
	return error;
}

int main(void)
{
	bool opened;
	char p[512], name[512];
	int parentFd, workFd;
	struct stat st;

	if (getuid() == 0) { printf("SKIP: run as an ordinary user\n"); return 0; }
	snprintf(base, sizeof(base), "%s/workdir-test-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
	if (!mkdtemp(base)) { perror("mkdtemp"); return 2; }

	// A work directory of the user's with what the overlay leaves: private/work without permissions
	// (the user's own here, as in a user namespace), and a file. The prefix itself is gone.
	dir("pfx.workdir");
	dir("pfx.workdir/private");
	dir("pfx.workdir/private/work");
	dir("pfx.workdir/private/work/index");
	file("pfx.workdir/private/work/index/x");
	mode("pfx.workdir/private/work", 0);
	CHECK(openAndEmpty("pfx", &opened) == 0);
	CHECK(opened);
	CHECK(!exists("pfx.workdir"));

	// A trailing slash on the prefix names the same work directory
	dir("p2.workdir");
	CHECK(openAndEmpty("p2/", &opened) == 0);
	CHECK(!exists("p2.workdir"));

	// No work directory: ENOENT, nothing touched
	CHECK(openAndEmpty("none", &opened) == ENOENT);
	CHECK(!opened);

	// A link in place of the work directory is never followed, and what it leads to stays
	dir("elsewhere");
	file("elsewhere/keep");
	at(p, sizeof(p), "lnk.workdir");
	CHECK(symlink("elsewhere", p) == 0);
	CHECK(openAndEmpty("lnk", &opened) == EPERM);
	CHECK(exists("elsewhere/keep"));
	CHECK(exists("lnk.workdir"));

	// A file in place of the work directory: refused
	file("f.workdir");
	CHECK(openAndEmpty("f", &opened) == EPERM);
	CHECK(exists("f.workdir"));

	// A link inside the work directory is removed as a link: its target's files stay
	dir("w.workdir");
	at(p, sizeof(p), "w.workdir/out");
	CHECK(symlink("../elsewhere", p) == 0);
	CHECK(openAndEmpty("w", &opened) == 0);
	CHECK(!exists("w.workdir"));
	CHECK(exists("elsewhere/keep"));

	// The root step leaves a "private" that is not root's alone: it is the user's to remove
	dir("u.workdir");
	dir("u.workdir/private");
	file("u.workdir/private/mine");
	at(p, sizeof(p), "u");
	CHECK(launcherOpenWorkdir(p, getuid(), &parentFd, &workFd, name, sizeof(name), &st) == 0);
	CHECK(strcmp(name, "u.workdir") == 0);
	CHECK(launcherEmptyWorkdir(workFd, &st, getuid()) == 0);
	CHECK(exists("u.workdir/private/mine"));
	// a work directory of someone else's is not emptied
	CHECK(launcherEmptyWorkdir(workFd, &st, getuid() + 1) == EPERM);
	CHECK(exists("u.workdir/private/mine"));
	close(workFd);
	close(parentFd);
	// and the uid check of the open step
	CHECK(launcherOpenWorkdir(p, getuid() + 1, &parentFd, &workFd, name, sizeof(name), &st) == EPERM);

	// A parent the user cannot write to: refused, as the user could not remove the work directory from it
	dir("ro");
	dir("ro/r.workdir");
	mode("ro", 0500);
	at(p, sizeof(p), "ro/r");
	CHECK(launcherOpenWorkdir(p, getuid(), &parentFd, &workFd, name, sizeof(name), &st) == EPERM);
	mode("ro", 0700);

	// The sticky bit: an entry of someone else's in a directory of someone else's cannot be removed
	{
		struct stat parent, entry;

		memset(&parent, 0, sizeof(parent));
		memset(&entry, 0, sizeof(entry));
		parent.st_mode = S_IFDIR | 01777; parent.st_uid = 0;
		entry.st_uid = 0;
		CHECK(!launcherMayUnlink(&parent, &entry, 1000));
		entry.st_uid = 1000;
		CHECK(launcherMayUnlink(&parent, &entry, 1000));
		entry.st_uid = 0; parent.st_uid = 1000;
		CHECK(launcherMayUnlink(&parent, &entry, 1000));
		parent.st_mode = S_IFDIR | 0777; parent.st_uid = 0;
		CHECK(launcherMayUnlink(&parent, &entry, 1000));
	}

	// What the root step removes, with this uid as "root" and another uid as the user.
	{
		uid_t me = getuid(), user = getuid() + 1;

		// An older launcher's work directory: overlayfs's "work" and "index" (mode 000) in it
		dir("lg.workdir");
		dir("lg.workdir/work");
		dir("lg.workdir/work/work");
		dir("lg.workdir/index");
		file("lg.workdir/index/00fb");
		mode("lg.workdir/work/work", 0);
		mode("lg.workdir/work", 0);
		mode("lg.workdir/index", 0);
		mode("lg.workdir", 0755);
		CHECK(emptyAs("lg.workdir", user, me) == 0);
		CHECK(!exists("lg.workdir/work"));
		CHECK(!exists("lg.workdir/index"));
		CHECK(exists("lg.workdir"));

		// darlingserver's "private" holding only overlayfs's directories, in a work directory of root's
		dir("pv.workdir");
		dir("pv.workdir/private");
		dir("pv.workdir/private/work");
		dir("pv.workdir/private/work/work");
		mode("pv.workdir/private/work/work", 0);
		mode("pv.workdir/private/work", 0);
		mode("pv.workdir", 0755);
		CHECK(emptyAs("pv.workdir", user, me) == 0);
		CHECK(!exists("pv.workdir/private"));

		// Any other directory of root's renamed to "<something>.workdir": its contents stay
		dir("victim.workdir");
		dir("victim.workdir/data");
		file("victim.workdir/data/f");
		file("victim.workdir/root-file");
		dir("victim.workdir/work");          // a "work" others may read: not overlayfs's
		file("victim.workdir/work/f");
		mode("victim.workdir/work", 0755);
		dir("victim.workdir/index");         // a root-only "index" has overlayfs's shape: it goes
		mode("victim.workdir/index", 0);
		mode("victim.workdir", 0755);
		CHECK(emptyAs("victim.workdir", user, me) == 0);
		CHECK(exists("victim.workdir/data/f"));
		CHECK(exists("victim.workdir/root-file"));
		CHECK(exists("victim.workdir/work/f"));
		CHECK(!exists("victim.workdir/index"));

		// A root-only "private" with anything besides overlayfs's directories is left whole
		dir("px.workdir");
		dir("px.workdir/private");
		dir("px.workdir/private/work");
		dir("px.workdir/private/keys");
		file("px.workdir/private/keys/k");
		mode("px.workdir/private/work", 0);
		mode("px.workdir", 0755);
		CHECK(emptyAs("px.workdir", user, me) == 0);
		CHECK(exists("px.workdir/private/keys/k"));
		mode("px.workdir/private/work", 0700);
		CHECK(exists("px.workdir/private/work"));

		// A link named "work" is not followed, and stays
		dir("ln.workdir");
		at(p, sizeof(p), "ln.workdir/work");
		CHECK(symlink("../elsewhere", p) == 0);
		CHECK(emptyAs("ln.workdir", user, me) == 0);
		CHECK(exists("ln.workdir/work"));
		CHECK(exists("elsewhere/keep"));

		// In a work directory of the user's, "work" and "index" are the user's to remove, not root's
		dir("uw.workdir");
		dir("uw.workdir/work");
		mode("uw.workdir/work", 0);
		CHECK(emptyAs("uw.workdir", me, user) == 0);
		CHECK(exists("uw.workdir/work"));
		mode("uw.workdir/work", 0700);

		// The directory test itself
		{
			struct stat d;

			memset(&d, 0, sizeof(d));
			d.st_mode = S_IFDIR | 0; d.st_uid = 0; d.st_dev = 5;
			CHECK(launcherIsOverlayDir(&d, 5, 0));
			d.st_mode = S_IFDIR | 0700;
			CHECK(launcherIsOverlayDir(&d, 5, 0));
			CHECK(!launcherIsOverlayDir(&d, 6, 0));
			d.st_mode = S_IFDIR | 0750;
			CHECK(!launcherIsOverlayDir(&d, 5, 0));
			d.st_mode = S_IFDIR | 0701;
			CHECK(!launcherIsOverlayDir(&d, 5, 0));
			d.st_mode = S_IFREG | 0600;
			CHECK(!launcherIsOverlayDir(&d, 5, 0));
			d.st_mode = S_IFDIR | 0700; d.st_uid = 1000;
			CHECK(!launcherIsOverlayDir(&d, 5, 0));
		}
	}

	// Bad prefixes
	CHECK(launcherOpenWorkdir("relative", getuid(), &parentFd, &workFd, name, sizeof(name), &st) == EINVAL);
	CHECK(launcherOpenWorkdir("/", getuid(), &parentFd, &workFd, name, sizeof(name), &st) == EINVAL);
	CHECK(launcherOpenWorkdir("/x/..", getuid(), &parentFd, &workFd, name, sizeof(name), &st) == EINVAL);

	// clean up
	{
		int fd = open(base, O_RDONLY | O_DIRECTORY);
		launcherRemoveTreeContents(fd);
		close(fd);
		rmdir(base);
	}

	if (g_failures == 0)
		printf("ok\n");
	return g_failures ? 1 : 0;
}
