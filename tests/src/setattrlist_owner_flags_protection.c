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
 * setattrlist(2) sets the owner and group (ATTR_CMN_OWNERID, ATTR_CMN_GRPID),
 * the BSD flags (ATTR_CMN_FLAGS, as chflags(2)) and, together with the access
 * mask, all of them in one call, as documented in the man page. A data
 * protection class (ATTR_CMN_DATA_PROTECT_FLAGS) is accepted too: macOS 26.7.3
 * x86_64 takes the classes 3 and 4 for a file and a folder (it refuses some
 * others, which this test does not pin: Darling accepts every class).
 *
 * Prints PASS and exits 0; the same checks pass on macOS 26.7.3.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef ATTR_CMN_DATA_PROTECT_FLAGS
#define ATTR_CMN_DATA_PROTECT_FLAGS 0x40000000
#endif

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static int set(const char *path, attrgroup_t common, const uint32_t *values, size_t count)
{
	struct attrlist al;
	memset(&al, 0, sizeof(al));
	al.bitmapcount = ATTR_BIT_MAP_COUNT;
	al.commonattr = common;
	errno = 0;
	return setattrlist(path, &al, (void *) values, count * sizeof(uint32_t), 0);
}

static uint32_t flags_of(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0 ? st.st_flags : 0xffffffff;
}

static void check_item(const char *path, int is_dir)
{
	uint32_t v[5];
	int r;

	v[0] = getuid();
	r = set(path, ATTR_CMN_OWNERID, v, 1);
	CHECK(r == 0, "%s: owner: %d errno %d", path, r, errno);
	v[0] = getgid();
	r = set(path, ATTR_CMN_GRPID, v, 1);
	CHECK(r == 0, "%s: group: %d errno %d", path, r, errno);

	v[0] = UF_HIDDEN;
	r = set(path, ATTR_CMN_FLAGS, v, 1);
	CHECK(r == 0 && (flags_of(path) & UF_HIDDEN), "%s: flags UF_HIDDEN: %d errno %d flags %x", path, r, errno, flags_of(path));
	v[0] = 0;
	r = set(path, ATTR_CMN_FLAGS, v, 1);
	CHECK(r == 0 && flags_of(path) == 0, "%s: flags 0: %d errno %d flags %x", path, r, errno, flags_of(path));

	for (uint32_t c = 3; c <= 4; c++) {
		v[0] = c;
		r = set(path, ATTR_CMN_DATA_PROTECT_FLAGS, v, 1);
		CHECK(r == 0, "%s: protection class %u: %d errno %d", path, c, r, errno);
	}

	// all at once, in the order of the attribute bits
	v[0] = getuid();
	v[1] = getgid();
	v[2] = is_dir ? 0711 : 0600;
	v[3] = 0;
	v[4] = 4;
	r = set(path, ATTR_CMN_OWNERID | ATTR_CMN_GRPID | ATTR_CMN_ACCESSMASK | ATTR_CMN_FLAGS | ATTR_CMN_DATA_PROTECT_FLAGS, v, 5);
	struct stat st;
	stat(path, &st);
	CHECK(r == 0 && (st.st_mode & 07777) == v[2], "%s: all at once: %d errno %d mode %o", path, r, errno, st.st_mode & 07777);

	// an attribute that cannot be set (here: a volume attribute on a file) leaves everything else alone
	struct attrlist al;
	memset(&al, 0, sizeof(al));
	al.bitmapcount = ATTR_BIT_MAP_COUNT;
	al.commonattr = ATTR_CMN_ACCESSMASK;
	al.volattr = ATTR_VOL_INFO | ATTR_VOL_NAME;
	uint32_t m[4] = { 0755, 0, 0, 0 };
	r = setattrlist(path, &al, m, sizeof(m), 0);
	stat(path, &st);
	CHECK(r == -1 && (st.st_mode & 07777) == (is_dir ? 0711 : 0600), "%s: refused attribute: %d errno %d mode %o",
		path, r, errno, st.st_mode & 07777);
}

int main(void)
{
	char dir[] = "/tmp/setattrlist_owner_flags.XXXXXX";
	char file[sizeof(dir) + 8];

	if (mkdtemp(dir) == NULL) {
		printf("FAIL mkdtemp: %s\n", strerror(errno));
		return 1;
	}
	snprintf(file, sizeof(file), "%s/file", dir);
	close(open(file, O_CREAT | O_WRONLY, 0644));

	check_item(file, 0);
	check_item(dir, 1);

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
