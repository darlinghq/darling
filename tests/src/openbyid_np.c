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
 * openbyid_np() and fsgetpath() exist as system calls; they never fail with
 * ENOSYS, which callers take to mean the call itself is missing.
 * openbyid_np() needs the superuser: anyone else gets EPERM (macOS 10.14 and
 * 26). The superuser gets the file, or ENOTSUP on a volume that can't look
 * files up by ID. fsgetpath() finds the path of a file the process has open,
 * or fails with ENOTSUP.
 *
 * Prints PASS and exits 0.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

extern int openbyid_np(fsid_t *fsid, fsobj_id_t *objid, int oflags);
extern ssize_t fsgetpath(char *buf, size_t bufsize, fsid_t *fsid, uint64_t objid);

int main(void)
{
	char path[] = "/tmp/openbyid_np.XXXXXX";
	struct statfs sfs;
	struct stat st, opened;
	char found[1024];
	int failures = 0;

	int fd = mkstemp(path);
	if (fd < 0 || fstat(fd, &st) != 0 || fstatfs(fd, &sfs) != 0) {
		perror("FAIL: setup");
		return 1;
	}

	fsobj_id_t objid = { (uint32_t)st.st_ino, (uint32_t)(st.st_ino >> 32) };
	errno = 0;
	int byid = openbyid_np(&sfs.f_fsid, &objid, O_RDONLY);
	if (byid >= 0) {
		if (geteuid() != 0) {
			printf("FAIL: openbyid_np succeeded without the superuser, expected EPERM\n");
			failures++;
		} else if (fstat(byid, &opened) != 0 || opened.st_ino != st.st_ino || opened.st_dev != st.st_dev) {
			printf("FAIL: openbyid_np opened another file\n");
			failures++;
		}
		close(byid);
	} else if (geteuid() != 0 && errno != EPERM) {
		printf("FAIL: openbyid_np: errno %d (%s), expected EPERM\n", errno, strerror(errno));
		failures++;
	} else if (geteuid() == 0 && errno != ENOTSUP) {
		printf("FAIL: openbyid_np: errno %d (%s), expected ENOTSUP\n", errno, strerror(errno));
		failures++;
	}

	errno = 0;
	ssize_t length = fsgetpath(found, sizeof(found), &sfs.f_fsid, st.st_ino);
	if (length >= 0) {
		struct stat by_path;
		if (stat(found, &by_path) != 0 || by_path.st_ino != st.st_ino) {
			printf("FAIL: fsgetpath gave %s, not the file\n", found);
			failures++;
		}
	} else if (errno != ENOTSUP) {
		printf("FAIL: fsgetpath: errno %d (%s), expected ENOTSUP\n", errno, strerror(errno));
		failures++;
	}

	close(fd);
	unlink(path);
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
