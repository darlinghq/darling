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
 * accessx_np() (the access_extended system call) checks a table of
 * descriptors, each naming a path and the rights wanted, and fills in one
 * result per descriptor: 0, or the errno that access() would give. A
 * descriptor with a name offset of 0 reuses the previous descriptor's path.
 * Malformed tables fail the whole call with EINVAL.
 *
 * Prints PASS and exits 0.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void check(const char *what, int got, int expected)
{
	if (got != expected) {
		printf("FAIL: %s: got %d (%s), expected %d (%s)\n", what, got, strerror(got), expected, strerror(expected));
		failures++;
	}
}

// A table of `count` descriptors followed by the given paths; descriptor i
// uses path names[i], or the previous one when names[i] is NULL.
static size_t build(char *buffer, size_t size, int count, const char **names, const int *flags)
{
	struct accessx_descriptor *table = (struct accessx_descriptor *)buffer;
	size_t offset = count * sizeof(*table);

	memset(buffer, 0, size);
	for (int i = 0; i < count; i++) {
		table[i].ad_flags = flags[i];
		if (names[i] == NULL) {
			table[i].ad_name_offset = 0;
			continue;
		}
		table[i].ad_name_offset = (unsigned int)offset;
		strcpy(buffer + offset, names[i]);
		offset += strlen(names[i]) + 1;
	}
	return offset;
}

int main(void)
{
	char dir[] = "/tmp/accessx_np.XXXXXX";
	char file[256], ro[256], missing[256], buffer[2048];
	int results[8];

	if (mkdtemp(dir) == NULL) {
		perror("FAIL: mkdtemp");
		return 1;
	}
	snprintf(file, sizeof(file), "%s/file", dir);
	snprintf(ro, sizeof(ro), "%s/read-only", dir);
	snprintf(missing, sizeof(missing), "%s/missing", dir);
	close(open(file, O_CREAT | O_WRONLY, 0644));
	close(open(ro, O_CREAT | O_WRONLY, 0444));

	const char *names[] = { file, NULL, NULL, missing, dir, NULL, ro };
	const int flags[] = { R_OK | W_OK, _READ_OK | _WRITE_OK | _DELETE_OK, X_OK, F_OK, _EXECUTE_OK, _RATTR_OK | _REXT_OK | _RPERM_OK, W_OK };
	size_t size = build(buffer, sizeof(buffer), 7, names, flags);

	memset(results, 0x55, sizeof(results));
	errno = 0;
	int ret = accessx_np((struct accessx_descriptor *)buffer, size, results, getuid());
	if (ret != 0) {
		printf("FAIL: accessx_np returned %d, errno %d (%s)\n", ret, errno, strerror(errno));
		return 1;
	}
	check("file read+write", results[0], 0);
	check("same file, extended read+write+delete", results[1], 0);
	check("same file, execute", results[2], EACCES);
	check("missing file", results[3], ENOENT);
	check("directory search", results[4], 0);
	check("same directory, read attributes", results[5], 0);
	if (getuid() != 0)
		check("read-only file, write", results[6], EACCES);

	// the first descriptor cannot refer back to a previous one
	const char *first_null[] = { NULL, file };
	const int two_flags[] = { R_OK, R_OK };
	size = build(buffer, sizeof(buffer), 2, first_null, two_flags);
	((struct accessx_descriptor *)buffer)[1].ad_name_offset = 2 * sizeof(struct accessx_descriptor);
	errno = 0;
	ret = accessx_np((struct accessx_descriptor *)buffer, size, results, getuid());
	check("first descriptor without a path", ret == -1 ? errno : 0, EINVAL);

	// a name offset past the end of the table
	const char *one[] = { file };
	size = build(buffer, sizeof(buffer), 1, one, two_flags);
	((struct accessx_descriptor *)buffer)[0].ad_name_offset = (unsigned int)size + 64;
	errno = 0;
	ret = accessx_np((struct accessx_descriptor *)buffer, size, results, getuid());
	check("name offset out of range", ret == -1 ? errno : 0, EINVAL);

	// too small to hold a descriptor and a name
	errno = 0;
	ret = accessx_np((struct accessx_descriptor *)buffer, sizeof(struct accessx_descriptor), results, getuid());
	check("table too small", ret == -1 ? errno : 0, EINVAL);

	unlink(file);
	unlink(ro);
	rmdir(dir);
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
