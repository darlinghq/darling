// CFLAGS: -framework CoreServices -framework CoreFoundation
// What FSCopyObjectSync and FSPathCopyObjectSync keep, as observed on macOS 26.7.3 (black box): the resource fork,
// Finder information, extended attributes, the quarantine record, the modification date and the mode. macOS also keeps
// the creation date, access control lists and the attributes of a symbolic link, which Darling does not store.
// One check differs from macOS on purpose: copying a folder, macOS leaves out the "._" files in it, also a file of
// the user that only has such a name ("the user's file beside x").
#include <CoreServices/CoreServices.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/xattr.h>
#include <unistd.h>

#define MODIFIED 1009843200 // 2002-01-01
#define BIG ((1 << 20) + 4097) // more than a host file system keeps in one attribute, and than one block of the copy

static int failures;
static char big[BIG], got[BIG + 1];
static const struct timeval times[2] = { { MODIFIED, 0 }, { MODIFIED, 0 } };
static const unsigned char finderInfo[32] = { [9] = 0x0c }; // a label colour
static const struct
{
	const char* name;
	const void* value;
	ssize_t size;
} attributes[] = {
	{ XATTR_FINDERINFO_NAME, finderInfo, sizeof(finderInfo) },
	{ "user.test", "user value", 10 },
	{ "com.apple.quarantine", "0081;00000000;test;", 19 },
	{ XATTR_RESOURCEFORK_NAME, "resource bytes", 14 }, // last: a folder takes none
};

static void expect(int ok, const char* path, const char* what)
{
	if (!ok)
	{
		printf("FAIL %s: %s\n", path, what);
		failures++;
	}
}

static void setup(int ok, const char* path)
{
	if (!ok)
	{
		perror(path);
		exit(2);
	}
}

static void put(const char* path, const char* text)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
	setup(fd >= 0 && write(fd, text, strlen(text)) == (ssize_t) strlen(text) && close(fd) == 0, path);
}

static void mark(const char* path, int folder, mode_t mode)
{
	for (int i = 0; i < (folder ? 3 : 4); i++)
		setup(setxattr(path, attributes[i].name, attributes[i].value, attributes[i].size, 0, 0) == 0, path);
	setup(chmod(path, mode) == 0 && utimes(path, times) == 0, path);
}

static void attribute(const char* path, const char* name, const void* value, ssize_t size)
{
	expect(getxattr(path, name, got, sizeof(got), 0, 0) == size && memcmp(got, value, size) == 0, path, name);
}

static void inspect(const char* dir, const char* item, int folder, mode_t mode)
{
	char path[128];
	struct stat st;
	snprintf(path, sizeof(path), "%s/%s", dir, item);
	for (int i = 0; i < (folder ? 3 : 4); i++)
		attribute(path, attributes[i].name, attributes[i].value, attributes[i].size);
	expect(stat(path, &st) == 0 && st.st_mtime == MODIFIED, path, "modification date");
	expect((st.st_mode & 07777) == mode, path, "mode");
}

static void inspectLink(const char* dir, const char* item, const char* target)
{
	char path[128], text[64];
	struct stat st;
	snprintf(path, sizeof(path), "%s/%s", dir, item);
	const ssize_t length = readlink(path, text, sizeof(text));
	expect(length == (ssize_t) strlen(target) && memcmp(text, target, length) == 0, path, "link");
	expect(lstat(path, &st) == 0 && st.st_mtime == MODIFIED, path, "modification date");
}

static int textIs(const char* path, const char* text)
{
	char read_[64] = { 0 };
	int fd = open(path, O_RDONLY);
	if (fd < 0)
		return 0;
	const ssize_t length = read(fd, read_, sizeof(read_) - 1);
	close(fd);
	return length == (ssize_t) strlen(text) && memcmp(read_, text, length) == 0;
}

static void copy(const char* source, const char* dir, int byPath, OptionBits options)
{
	OSStatus err;
	if (byPath)
		err = FSPathCopyObjectSync(source, dir, NULL, NULL, options);
	else
	{
		FSRef from, to;
		err = FSPathMakeRefWithOptions((const UInt8*) source, kFSPathMakeRefDoNotFollowLeafSymlink, &from, NULL);
		if (err == noErr)
			err = FSPathMakeRef((const UInt8*) dir, &to, NULL);
		if (err == noErr)
			err = FSCopyObjectSync(&from, &to, NULL, NULL, options);
	}
	expect(err == noErr, source, "copy");
}

// Where a large attribute takes a "._" file (Darling, not APFS), a "._" file of the user's own at the target makes the
// copy fail and stays; elsewhere the copy works and leaves it alone
static void ownFileInTheWay(const char* dir)
{
	struct stat st;
	setup(mkdir(dir, 0755) == 0, dir);
	const int overflows = lstat("._big", &st) == 0;
	char own[32], made[32];
	snprintf(own, sizeof(own), "%s/._big", dir);
	snprintf(made, sizeof(made), "%s/big", dir);
	put(own, "mine");
	OSStatus err = FSPathCopyObjectSync("big", dir, NULL, NULL, kFSFileOperationDefaultOptions);
	expect(overflows ? err != noErr && lstat(made, &st) != 0 : err == noErr, dir, "status beside a file of the user");
	expect(textIs(own, "mine"), own, "the user's file");
}

// The large resource fork, alone and inside a folder, and that no staged file is left behind
static void inspectBig(const char* dir)
{
	char path[128];
	snprintf(path, sizeof(path), "%s/big", dir);
	attribute(path, XATTR_RESOURCEFORK_NAME, big, BIG);
	snprintf(path, sizeof(path), "%s/bigfolder/big", dir);
	attribute(path, XATTR_RESOURCEFORK_NAME, big, BIG);
	DIR* d = opendir(dir);
	setup(d != NULL, dir);
	for (struct dirent* entry; (entry = readdir(d)) != NULL;)
		expect(strstr(entry->d_name, ".fsop.") == NULL, dir, entry->d_name);
	closedir(d);
}

int main(void)
{
	char top[] = "/tmp/fs_copy_metadata.XXXXXX";
	setup(mkdtemp(top) && chdir(top) == 0 && mkdir("folder", 0755) == 0 && mkdir("bigfolder", 0755) == 0, top);
	put("file", "data");
	put("setuid", "data");
	put("folder/inner", "data");
	put("folder/setuid", "data");
	put("folder/a", "data");
	setup(link("folder/a", "folder/b") == 0 && symlink("no such/item", "link") == 0
			&& symlink("inner", "folder/link") == 0, "links");
	mark("file", 0, 0400);
	mark("setuid", 0, 04755);
	mark("folder/inner", 0, 0400);
	mark("folder/setuid", 0, 04755);
	mark("folder", 1, 0500);
	put("hidden", "data");
	setup(chflags("hidden", UF_HIDDEN) == 0, "hidden");
	setup(lutimes("link", times) == 0 && lutimes("folder/link", times) == 0, "links");
	// an ordinary file of the user with the name a "._" file of x would have
	setup(mkdir("dots", 0755) == 0, "dots");
	put("dots/x", "data");
	put("dots/._x", "mine");
	mark("dots/x", 0, 0644);
	memset(big, 'r', BIG);
	put("big", "data");
	put("bigfolder/big", "data");
	setup(setxattr("big", XATTR_RESOURCEFORK_NAME, big, BIG, 0, 0) == 0
			&& setxattr("bigfolder/big", XATTR_RESOURCEFORK_NAME, big, BIG, 0, 0) == 0, "big");

	for (int byPath = 0; byPath < 2; byPath++)
	{
		const char* dir = byPath ? "P" : "D";
		const char* items[] = { "../file", "../setuid", "../folder", "../link", "../big", "../bigfolder", "../hidden",
			"../dots" };
		setup(mkdir(dir, 0755) == 0 && chdir(dir) == 0, dir);
		for (int i = 0; i < 8; i++)
			copy(items[i], ".", byPath, kFSFileOperationDefaultOptions);
		inspect(".", "file", 0, 0400);
		inspect(".", "setuid", 0, 04755);
		inspect(".", "folder", 1, 0500);
		inspect(".", "folder/inner", 0, 0400);
		inspect(".", "folder/setuid", 0, 04755);
		inspectLink(".", "link", "no such/item");
		inspectLink(".", "folder/link", "inner");
		inspect(".", "dots/x", 0, 0644);
		expect(textIs("dots/._x", "mine"), dir, "the user's file beside x");
		struct stat a, b;
		expect(stat("hidden", &a) == 0 && (a.st_flags & UF_HIDDEN), dir, "hidden flag");
		expect(stat("folder/a", &a) == 0 && stat("folder/b", &b) == 0 && a.st_ino != b.st_ino && a.st_nlink == 1
				&& b.st_nlink == 1, dir, "two hard links become two files");

		inspectBig(".");
		copy("../big", ".", byPath, kFSFileOperationOverwrite);
		copy("../bigfolder", ".", byPath, kFSFileOperationOverwrite);
		inspectBig(".");
		setup(chdir("..") == 0, top);
		ownFileInTheWay(byPath ? "R1" : "R0");
	}

	printf("%s\n", failures ? "FAILED" : "PASSED");
	return failures != 0;
}
