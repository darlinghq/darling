/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * fsgetpath() returns the path of a file system object given its volume ID
 * (st_dev) and object ID (st_ino). The length returned includes the
 * terminating NUL. Checked here for objects a program has just opened, for a
 * file that is only mapped (its descriptor closed, as dyld leaves its shared
 * cache), for object ID 2 (the root of the volume), and for the errors: a
 * buffer too small (ENOSPC), a size above a page (EINVAL), a size of 0
 * (ENOMEM up to macOS 10.14, EINVAL later), and an object that does not exist
 * on the volume (ENOENT). Object ID 2 of a volume in a volume group (the Data
 * volume since macOS 10.15) is the group's root, "/".
 *
 * The temporary files are created in the working directory, which must be on
 * a writable volume. Prints PASS and exits 0.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <unistd.h>

extern ssize_t fsgetpath(char *buf, size_t bufsize, fsid_t *fsid, uint64_t objid);

static int failures;

static void fail(const char *what)
{
	printf("FAIL: %s\n", what);
	failures++;
}

static void fsid_of(const struct stat *st, fsid_t *fsid)
{
	fsid->val[0] = st->st_dev;
	fsid->val[1] = 0;
}

/* fsgetpath() of the object `st` describes must give `expected` (a real path) */
static void check_path(const char *what, const struct stat *st, const char *expected)
{
	char buf[MAXPATHLEN];
	fsid_t fsid;
	ssize_t len;

	fsid_of(st, &fsid);
	memset(buf, 'x', sizeof(buf));
	len = fsgetpath(buf, sizeof(buf), &fsid, st->st_ino);
	if (len < 0) {
		printf("FAIL: %s: fsgetpath errno %d\n", what, errno);
		failures++;
		return;
	}
	if (len != (ssize_t)strlen(expected) + 1 || strcmp(buf, expected) != 0) {
		printf("FAIL: %s: got %zd \"%.*s\", expected %zu \"%s\"\n", what, len,
			(int)(len > 0 && len < (ssize_t)sizeof(buf) ? len : 0), buf, strlen(expected) + 1, expected);
		failures++;
	}
}

static void check_error(const char *what, const struct stat *st, uint64_t objid, size_t size, int expected)
{
	char buf[MAXPATHLEN];
	fsid_t fsid;
	ssize_t len;

	fsid_of(st, &fsid);
	errno = 0;
	len = fsgetpath(buf, size, &fsid, objid);
	if (len != -1 || errno != expected) {
		printf("FAIL: %s: got %zd errno %d, expected -1 errno %d\n", what, len, errno, expected);
		failures++;
	}
}

int main(void)
{
	char cwd[MAXPATHLEN], dir[MAXPATHLEN], open_path[MAXPATHLEN], mapped_path[MAXPATHLEN], mount_on[MAXPATHLEN];
	struct stat st_open, st_mapped, st_root;
	struct statfs sfs;
	void *map;
	int fd;

	if (getcwd(cwd, sizeof(cwd)) == NULL || realpath(cwd, dir) == NULL) {
		fail("getcwd");
		return 1;
	}
	/* the root directory is "/", not followed by another slash */
	const char *sep = strcmp(dir, "/") == 0 ? "" : "/";
	snprintf(open_path, sizeof(open_path), "%s%sfsgetpath-open.%d", dir, sep, getpid());
	snprintf(mapped_path, sizeof(mapped_path), "%s%sfsgetpath-mapped.%d", dir, sep, getpid());

	/* an open file */
	fd = open(open_path, O_RDWR | O_CREAT | O_EXCL, 0600);
	if (fd < 0 || fstat(fd, &st_open) != 0) {
		fail("create the open file");
		return 1;
	}
	check_path("open file", &st_open, open_path);

	/* a file only mapped: the descriptor is closed before the lookup */
	int mfd = open(mapped_path, O_RDWR | O_CREAT | O_EXCL, 0600);
	if (mfd < 0 || ftruncate(mfd, 4096) != 0 || fstat(mfd, &st_mapped) != 0) {
		fail("create the mapped file");
		return 1;
	}
	map = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE, mfd, 0);
	close(mfd);
	if (map == MAP_FAILED) {
		fail("mmap");
		return 1;
	}
	check_path("mapped file", &st_mapped, mapped_path);

	/* object ID 2 is the root of the volume */
	if (statfs(dir, &sfs) != 0) {
		fail("statfs");
		return 1;
	}
	if (realpath(sfs.f_mntonname, mount_on) == NULL || stat(mount_on, &st_root) != 0) {
		fail("stat the mount point");
		return 1;
	}
	if (st_root.st_dev == st_open.st_dev) {
		struct stat by_two = st_open;
		by_two.st_ino = 2;
		/* a volume in a volume group (the Data volume since macOS 10.15) has the group's root, "/" */
		char buf[MAXPATHLEN];
		fsid_t fsid;
		fsid_of(&by_two, &fsid);
		ssize_t len = fsgetpath(buf, sizeof(buf), &fsid, 2);
		if (len < 0 || (strcmp(buf, mount_on) != 0 && strcmp(buf, "/") != 0) || len != (ssize_t)strlen(buf) + 1) {
			printf("FAIL: object ID 2: got %zd errno %d, expected \"%s\"\n", len, len < 0 ? errno : 0, mount_on);
			failures++;
		}
	} else
		fail("mount point on another volume than its files");

	/* errors */
	check_error("buffer too small", &st_open, st_open.st_ino, 4, ENOSPC);
	/* size 0: ENOMEM on macOS 10.14, EINVAL on later versions */
	{
		char buf[16];
		fsid_t fsid;
		fsid_of(&st_open, &fsid);
		errno = 0;
		ssize_t len = fsgetpath(buf, 0, &fsid, st_open.st_ino);
		if (len != -1 || (errno != ENOMEM && errno != EINVAL)) {
			printf("FAIL: size 0: got %zd errno %d, expected -1 errno ENOMEM or EINVAL\n", len, errno);
			failures++;
		}
	}
	check_error("size above a page", &st_open, st_open.st_ino, 4097 + 4096, EINVAL);

	/* a file that no longer exists */
	{
		struct stat st_gone;
		char gone_path[MAXPATHLEN];
		snprintf(gone_path, sizeof(gone_path), "%s%sfsgetpath-gone.%d", dir, sep, getpid());
		int gfd = open(gone_path, O_RDWR | O_CREAT | O_EXCL, 0600);
		if (gfd < 0 || fstat(gfd, &st_gone) != 0) {
			fail("create the removed file");
			return 1;
		}
		close(gfd);
		unlink(gone_path);
		check_error("removed file", &st_gone, st_gone.st_ino, MAXPATHLEN, ENOENT);
	}

	munmap(map, 4096);
	close(fd);
	unlink(open_path);
	unlink(mapped_path);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
