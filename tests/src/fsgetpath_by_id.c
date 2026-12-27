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
 * fsgetpath() finds, by (fsid, object ID), an object whose IDs the process was given, also when no descriptor or
 * mapping refers to it: by getattrlist() (files, directories, symbolic links, a hard link), stat(), lstat(),
 * fstatat(), fgetattrlist() and getattrlistbulk(). It follows a rename made by the process or within a directory by
 * another one; a removed or unknown ID is ENOENT quickly. The ID of the parent directory, which getattrlist() gives
 * with ATTR_CMN_PARENTID, is found too (Foundation looks the parent up like this when it replaces a file). A file reference URL resolves to the current path.
 * Observed on macOS 10.14.4 and 26.7.3, which find every object of the volume; Darling finds only objects the
 * process can name (see fsgetpath.c), so nothing here depends on more than that.
 *
 * Link with CoreFoundation. The temporary files are created in /private/tmp, whatever the working directory is: in
 * Darling a directory of the host can be on a mount that is not in the guest's list of volumes, and there an ID that
 * is gone gives ENOTSUP. With an argument, a folder such as ~/Documents, a file created there is looked up too; in
 * Darling that folder is a link to one of the host. Prints PASS and exits 0.
 */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <CoreFoundation/CoreFoundation.h>

extern char** environ;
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

// the IDs as stat() and friends give them: st_ino on the volume of the file
static struct ids stat_ids(const char* path, int (*call)(const char*, struct stat*))
{
	struct ids ids = { { { 0, 0 } }, 0 };
	struct statfs fs;
	struct stat st;

	if (call(path, &st) != 0 || statfs(".", &fs) != 0)
	{
		EXPECT(0, "stat %s: %s", path, strerror(errno));
		return ids;
	}
	ids.fsid = fs.f_fsid;
	ids.obj = st.st_ino;
	return ids;
}

static int call_fstatat(const char* path, struct stat* st)
{
	return fstatat(AT_FDCWD, path, st, 0);
}

static void stat_cases(void)
{
	create("by-stat");
	create("by-lstat");
	create("by-fstatat");
	create("by-fgetattrlist");

	expect_found("stat()", stat_ids("by-stat", stat), "by-stat");
	expect_found("lstat()", stat_ids("by-lstat", lstat), "by-lstat");
	expect_found("fstatat()", stat_ids("by-fstatat", call_fstatat), "by-fstatat");

	struct attrlist al = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_FSID | ATTR_CMN_OBJID };
	struct { uint32_t length; fsid_t fsid; fsobj_id_t obj; } __attribute__((packed)) out;
	int fd = open("by-fgetattrlist", O_RDONLY);
	int ret = fgetattrlist(fd, &al, &out, sizeof(out), 0);

	close(fd);
	EXPECT(ret == 0, "fgetattrlist: %s", strerror(errno));
	if (ret == 0)
	{
		struct ids ids = { out.fsid, ((uint64_t) out.obj.fid_generation << 32) | out.obj.fid_objno };
		expect_found("fgetattrlist()", ids, "by-fgetattrlist");
	}

	unlink("by-stat");
	unlink("by-lstat");
	unlink("by-fstatat");
	unlink("by-fgetattrlist");
}

static void bulk_case(void)
{
	struct attrlist al = { .bitmapcount = ATTR_BIT_MAP_COUNT,
		.commonattr = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_NAME | ATTR_CMN_FSID | ATTR_CMN_OBJID };
	char records[1024];
	struct ids ids = { { { 0, 0 } }, 0 };
	int fd;

	mkdir("bulk", 0755);
	create("bulk/entry");
	fd = open("bulk", O_RDONLY);
	int count = getattrlistbulk(fd, &al, records, sizeof(records), 0);
	close(fd);
	EXPECT(count == 1, "getattrlistbulk: %d %s", count, strerror(errno));
	if (count == 1)
	{
		// length, returned attributes, name reference, fsid, object ID
		const char* p = records + 4 + sizeof(attribute_set_t) + sizeof(attrreference_t);
		fsobj_id_t obj;

		memcpy(&ids.fsid, p, sizeof(ids.fsid));
		memcpy(&obj, p + sizeof(ids.fsid), sizeof(obj));
		ids.obj = ((uint64_t) obj.fid_generation << 32) | obj.fid_objno;
		expect_found("getattrlistbulk()", ids, "bulk/entry");
	}
	unlink("bulk/entry");
	rmdir("bulk");
}

// the ID of the parent directory, as getattrlist() or fgetattrlist() gives it with the attributes of an object
static struct ids parent_ids(const char* path, bool by_descriptor)
{
	struct attrlist al = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_FSID | ATTR_CMN_PARENTID };
	struct { uint32_t length; fsid_t fsid; uint64_t parent; } __attribute__((packed)) out = { 0 };
	int fd = by_descriptor ? open(path, O_RDONLY) : -1;
	int ret = by_descriptor ? fgetattrlist(fd, &al, &out, sizeof(out), 0) : getattrlist(path, &al, &out, sizeof(out), 0);

	EXPECT(ret == 0, "parent ID of %s: %s", path, strerror(errno));
	if (fd >= 0)
		close(fd);
	return (struct ids) { out.fsid, out.parent };
}

static void run_shell(char* command)
{
	char* const sh[] = { "sh", "-c", command, NULL };
	int status = -1;
	pid_t pid;

	if (posix_spawn(&pid, "/bin/sh", NULL, NULL, sh, environ) != 0 || waitpid(pid, &status, 0) != pid || status != 0)
		EXPECT(0, "failed: %s", command);
}

// Parent directories that are only known from the attributes of what is in them. A shell makes them, so that this
// process has not asked for their IDs in any other way.
static void parent_cases(void)
{
	char got[PATH_MAX];

	run_shell("mkdir -p p1/in p2 p3 && touch p1/in/file p2/file p3/file && ln p2/file p3/hard");
	expect_found("parent directory", parent_ids("p1/in/file", false), "p1/in");
	expect_found("parent directory of a descriptor", parent_ids("p1/in", true), "p1");
	expect_found("parent directory of a file with two links", parent_ids("p2/file", false), "p2");

	struct ids moved = parent_ids("p3/file", false);
	rename("p3", "p3-renamed");
	expect_found("renamed parent directory", moved, "p3-renamed");
	run_shell("rm -r p3-renamed");
	expect_error("removed parent directory", moved, ENOENT);
	run_shell("rm -r p1 p2");

	struct ids root = parent_ids("/usr", false);
	ssize_t len = fsgetpath(got, sizeof(got), &root.fsid, root.obj);
	EXPECT(len == 2 && strcmp(got, "/") == 0, "parent directory of /usr: %zd %s", len, len > 0 ? got : strerror(errno));
}

static void rename_cases(void)
{
	mkdir("moving", 0755);
	create("moving/child");
	create("other-process");

	struct ids child = ids_of("moving/child"), other = ids_of("other-process");

	rename("moving", "moved-dir");
	expect_found("file in a renamed directory", child, "moved-dir/child");

	char* const mv[] = { "mv", "other-process", "other-process-renamed", NULL };
	pid_t pid;
	int status = -1;
	if (posix_spawn(&pid, "/bin/mv", NULL, NULL, mv, environ) != 0 || waitpid(pid, &status, 0) != pid || status != 0)
		EXPECT(0, "mv failed");
	expect_found("renamed by another process", other, "other-process-renamed");

	unlink("other-process-renamed");
	unlink("moved-dir/child");
	rmdir("moved-dir");
}

// a removed object and an ID nothing has had are ENOENT without a long search
static void stale_cases(void)
{
	create("stale");

	struct ids stale = ids_of("stale"), unknown = stale;
	struct timespec start, end;

	unknown.obj = 0x7ffffff0;
	unlink("stale");
	clock_gettime(CLOCK_MONOTONIC, &start);
	for (int i = 0; i < 10; i++)
	{
		expect_error("stale ID", stale, ENOENT);
		expect_error("unknown ID", unknown, ENOENT);
	}
	clock_gettime(CLOCK_MONOTONIC, &end);

	double seconds = end.tv_sec - start.tv_sec + (end.tv_nsec - start.tv_nsec) / 1e9;
	printf("20 failing lookups: %.3f s\n", seconds);
	EXPECT(seconds < 1.0, "20 failing lookups took %.3f s", seconds);
}

static void url_path(CFURLRef url, char* out, size_t size)
{
	out[0] = 0;
	CFURLRef path_url = url ? CFURLCreateFilePathURL(NULL, url, NULL) : NULL;

	if (path_url)
	{
		CFURLGetFileSystemRepresentation(path_url, true, (UInt8*) out, size);
		CFRelease(path_url);
	}
}

static void reference_url_case(void)
{
	char want[PATH_MAX], got[PATH_MAX];

	create("referenced");
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) "referenced", 10, false);
	CFURLRef ref = CFURLCreateFileReferenceURL(NULL, url, NULL);

	if (!ref)
		printf("SKIP: CFURLCreateFileReferenceURL() returns NULL\n");
	else
	{
		realpath("referenced", want);
		url_path(ref, got, sizeof(got));
		EXPECT(strcmp(got, want) == 0, "file reference URL: got %s, want %s", got, want);

		rename("referenced", "referenced-again");
		realpath("referenced-again", want);
		url_path(ref, got, sizeof(got));
		EXPECT(strcmp(got, want) == 0, "file reference URL after rename: got %s, want %s", got, want);
		printf("file reference URL checked\n");
		CFRelease(ref);
	}
	CFRelease(url);
	unlink("referenced");
	unlink("referenced-again");
}

int main(int argc, char** argv)
{
	char dir[] = "fsgetpath-by-id.XXXXXX";

	if (chdir("/private/tmp") != 0 || !mkdtemp(dir) || chdir(dir) != 0)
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

	stat_cases();
	bulk_case();
	parent_cases();
	rename_cases();
	stale_cases();
	reference_url_case();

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
