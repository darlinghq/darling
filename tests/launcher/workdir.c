// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of removing a prefix's overlay work directory (src/startup/launcher-workdir.c), run as
// an ordinary user in a directory it makes itself. The root step is checked for what it refuses: a
// "private" directory that is not root's is left to the user.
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
