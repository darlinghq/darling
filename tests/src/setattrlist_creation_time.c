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
 * setattrlist(2) accepts the creation time (ATTR_CMN_CRTIME), alone and
 * together with the attributes that follow it in the buffer. The other
 * attributes of the same call are applied from the right place in the buffer.
 * This is what Foundation does when a file's NSURLCreationDateKey and
 * NSURLFileSecurityKey are set together (the creation time, the owner, the
 * group and the access mask in one call), for example when it saves a file
 * by replacing it with a new copy that keeps the old one's metadata.
 *
 * Whether the creation time is kept depends on the file system (Darling's
 * cannot keep one: Linux has no way to set a file's birth time), so it is
 * not checked here. A buffer too short for the attributes asked for is
 * refused with EINVAL.
 *
 * Prints PASS and exits 0; the same checks pass on macOS 10.14.4 (x86_64).
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static int set(const char *path, attrgroup_t common, const void *buffer, size_t size, int use_fd)
{
	struct attrlist al;
	memset(&al, 0, sizeof(al));
	al.bitmapcount = ATTR_BIT_MAP_COUNT;
	al.commonattr = common;
	errno = 0;
	if (!use_fd)
		return setattrlist(path, &al, (void *) buffer, size, 0);

	int fd = open(path, O_RDONLY);
	if (fd < 0)
		return -1;
	int r = fsetattrlist(fd, &al, (void *) buffer, size, 0);
	int e = errno;
	close(fd);
	errno = e;
	return r;
}

static void check_item(const char *path, int is_dir, int use_fd)
{
	const char *how = use_fd ? "fsetattrlist" : "setattrlist";
	struct stat st;
	int r;

	// the creation time alone
	struct timespec crtime = { 1000000000, 0 };
	r = set(path, ATTR_CMN_CRTIME, &crtime, sizeof(crtime), use_fd);
	CHECK(r == 0, "%s %s: creation time: %d errno %d", how, path, r, errno);

	// the creation time, the modification time and the access mask: the last two come after the creation time
	struct __attribute__((packed)) {
		struct timespec crtime;
		struct timespec modtime;
		uint32_t mode;
	} times_mode = { { 1000000000, 0 }, { 1100000000, 0 }, is_dir ? 0711 : 0600 };
	r = set(path, ATTR_CMN_CRTIME | ATTR_CMN_MODTIME | ATTR_CMN_ACCESSMASK, &times_mode, sizeof(times_mode), use_fd);
	stat(path, &st);
	CHECK(r == 0 && st.st_mtimespec.tv_sec == 1100000000 && (st.st_mode & 07777) == times_mode.mode,
		"%s %s: creation time, modification time, mode: %d errno %d mtime %ld mode %o", how, path, r, errno,
		(long) st.st_mtimespec.tv_sec, st.st_mode & 07777);

	// the creation time, the owner, the group and the access mask, as Foundation sets them
	struct __attribute__((packed)) {
		struct timespec crtime;
		uint32_t owner;
		uint32_t group;
		uint32_t mode;
	} security = { { 1000000000, 0 }, getuid(), getgid(), is_dir ? 0755 : 0644 };
	r = set(path, ATTR_CMN_CRTIME | ATTR_CMN_OWNERID | ATTR_CMN_GRPID | ATTR_CMN_ACCESSMASK, &security,
		sizeof(security), use_fd);
	stat(path, &st);
	CHECK(r == 0 && (st.st_mode & 07777) == security.mode, "%s %s: creation time, owner, group, mode: %d errno %d mode %o",
		how, path, r, errno, st.st_mode & 07777);

	// no room for the modification time that follows the creation time: nothing is changed
	r = set(path, ATTR_CMN_CRTIME | ATTR_CMN_MODTIME, &times_mode, sizeof(struct timespec), use_fd);
	stat(path, &st);
	CHECK(r == -1 && errno == EINVAL && st.st_mtimespec.tv_sec == 1100000000,
		"%s %s: short buffer: %d errno %d mtime %ld", how, path, r, errno, (long) st.st_mtimespec.tv_sec);
}

int main(void)
{
	char dir[] = "/tmp/setattrlist_creation_time.XXXXXX";
	char file[sizeof(dir) + 8];

	if (mkdtemp(dir) == NULL) {
		printf("FAIL mkdtemp: %s\n", strerror(errno));
		return 1;
	}
	snprintf(file, sizeof(file), "%s/file", dir);
	close(open(file, O_CREAT | O_WRONLY, 0644));

	for (int use_fd = 0; use_fd <= 1; use_fd++) {
		check_item(file, 0, use_fd);
		check_item(dir, 1, use_fd);
	}

	chmod(dir, 0700);
	unlink(file);
	rmdir(dir);

	if (failures) {
		printf("FAIL (%d)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
