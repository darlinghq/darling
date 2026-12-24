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
 * fsgetpath() finds every existing object of a volume by (fsid, object ID), also one that no descriptor or mapping
 * of the calling process refers to: files, directories, symbolic links, a hard link and a renamed file, as
 * getattrlist(ATTR_CMN_FSID | ATTR_CMN_OBJID) names them; a removed object is ENOENT. Observed on macOS 10.14.4
 * and 26.7.3.
 *
 * The temporary files are created in the working directory, which must be on a writable volume. With an argument,
 * a folder such as ~/Documents, a file created there is looked up too; in Darling that folder is a link to one of
 * the host. Prints PASS and exits 0.
 */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

extern ssize_t fsgetpath(char* buf, size_t size, fsid_t* fsid, uint64_t obj);

struct ids
{
	fsid_t fsid;
	uint64_t obj;
};

static int failures;

#define EXPECT(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static struct ids ids_of(const char* path)
{
	struct attrlist al = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_FSID | ATTR_CMN_OBJID };
	struct { uint32_t length; fsid_t fsid; fsobj_id_t obj; } __attribute__((packed)) out;
	struct ids ids = { { { 0, 0 } }, 0 };

	if (getattrlist(path, &al, &out, sizeof(out), FSOPT_NOFOLLOW) != 0)
	{
		EXPECT(0, "getattrlist %s: %s", path, strerror(errno));
		return ids;
	}
	ids.fsid = out.fsid;
	ids.obj = ((uint64_t) out.obj.fid_generation << 32) | out.obj.fid_objno;
	return ids;
}

// the path of `ids` must be the canonical path of the object `path`
static void expect_found(const char* what, struct ids ids, const char* path)
{
	char got[PATH_MAX], want[PATH_MAX], parent[PATH_MAX];
	const char* leaf = strrchr(path, '/');
	ssize_t len = fsgetpath(got, sizeof(got), &ids.fsid, ids.obj);

	if (len < 0)
	{
		EXPECT(0, "%s: fsgetpath: %s", what, strerror(errno));
		return;
	}
	// canonical parent, the last component as it is (it may be a link)
	snprintf(parent, sizeof(parent), "%.*s", leaf ? (int) (leaf - path) : 1, leaf ? path : ".");
	if (!realpath(parent, want))
	{
		EXPECT(0, "%s: realpath %s: %s", what, parent, strerror(errno));
		return;
	}
	strlcat(want, "/", sizeof(want));
	strlcat(want, leaf ? leaf + 1 : path, sizeof(want));
	EXPECT(strcmp(got, want) == 0 && len == (ssize_t) strlen(want) + 1, "%s: got %s, want %s", what, got, want);
}

static void expect_error(const char* what, struct ids ids, int error)
{
	char got[PATH_MAX];
	ssize_t len = fsgetpath(got, sizeof(got), &ids.fsid, ids.obj);

	EXPECT(len == -1 && errno == error, "%s: %zd %s, want errno %d", what, len, len < 0 ? strerror(errno) : got, error);
}

static void create(const char* path)
{
	int fd = open(path, O_CREAT | O_EXCL | O_WRONLY, 0644);

	EXPECT(fd >= 0, "create %s: %s", path, strerror(errno));
	close(fd);
}

int main(int argc, char** argv)
{
	char dir[] = "fsgetpath-by-id.XXXXXX";

	if (!mkdtemp(dir) || chdir(dir) != 0)
	{
		perror(dir);
		return 1;
	}
	create("file");
	mkdir("a", 0755);
	mkdir("a/b", 0755);
	create("a/b/deep");
	symlink("file", "symlink");
	link("file", "a/hard");

	struct ids file = ids_of("file"), sub = ids_of("a/b"), deep = ids_of("a/b/deep"), sl = ids_of("symlink");
	// either link is a right answer for a file with two of them
	{
		char got[PATH_MAX];
		ssize_t len = fsgetpath(got, sizeof(got), &file.fsid, file.obj);
		size_t n = len > 0 ? strlen(got) : 0;
		EXPECT(len > 0 && ((n > 5 && strcmp(got + n - 5, "/file") == 0) || (n > 7 && strcmp(got + n - 7, "/a/hard") == 0)),
			"closed file with two links: %zd %s", len, len > 0 ? got : strerror(errno));
	}
	expect_found("directory", sub, "a/b");
	expect_found("file in a directory", deep, "a/b/deep");
	expect_found("symbolic link", sl, "symlink");

	// a file of the system, which this process neither opened nor mapped
	const char* sys = "/System/Library/CoreServices/SystemVersion.plist";
	expect_found("system file", ids_of(sys), sys);

	rename("a/b/deep", "a/moved");
	expect_found("renamed file", deep, "a/moved");

	unlink("a/moved");
	expect_error("removed file", deep, ENOENT);
	rmdir("a/b");
	expect_error("removed directory", sub, ENOENT);

	if (argc > 1)
	{
		char target[PATH_MAX];

		snprintf(target, sizeof(target), "%s/%s", argv[1], dir);
		create(target);
		expect_found("file in the given folder", ids_of(target), target);
		unlink(target);
	}

	unlink("a/hard");
	unlink("symlink");
	unlink("file");
	rmdir("a");
	chdir("..");
	rmdir(dir);

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
