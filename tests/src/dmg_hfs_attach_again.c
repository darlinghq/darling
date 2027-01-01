// ARGS: /Volumes/SystemRoot$PWD/tests/fixtures/hfs-large-fork-test.dmg
// Copyright (C) 2026 Lubos Dolezel
//
// An HFS+ image is attached, read and detached, twice. "large.txt" on it has a resource fork of 100000 bytes, more than an
// extended attribute of a Linux file system can hold, and Finder Info; "small.txt" has a fork of 300 bytes. Both arrive
// whole by getxattr, also in parts, and are listed. While a directory of the volume is open, a
// detach fails and leaves the volume in place; after closedir it succeeds, and the image can be attached again.
// hfs-large-fork-test.dmg was made on macOS 26.7.3 with hdiutil; byte i of a fork is i * 7 modulo 251.
// Passes unchanged on macOS 26.7.3 and 10.14.4. Usage: dmg_hfs_attach_again <hfs-large-fork-test.dmg>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

extern char** environ;
static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); failures++; } } while (0)

#define VOLUME "/Volumes/Large Fork Test"
#define RF "com.apple.ResourceFork"
#define FI "com.apple.FinderInfo"

static int hdiutil(const char* const* args)
{
	pid_t pid;
	int status;
	if (posix_spawn(&pid, "/usr/bin/hdiutil", NULL, NULL, (char* const*) args, environ) != 0)
		return -1;
	return waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int is_pattern(const unsigned char* data, size_t from, size_t size)
{
	for (size_t i = 0; i < size; i++)
		if (data[i] != (from + i) * 7 % 251)
			return 0;
	return 1;
}

static void check_fork(const char* path, size_t size)
{
	unsigned char* data = malloc(size + 10);
	CHECK(getxattr(path, RF, NULL, 0, 0, 0) == (ssize_t) size);
	CHECK(getxattr(path, RF, data, size + 10, 0, 0) == (ssize_t) size && is_pattern(data, 0, size));
	memset(data, 0, size);
	CHECK(getxattr(path, RF, data, 100, (unsigned) size - 200, 0) == 100 && is_pattern(data, size - 200, 100));
	CHECK(getxattr(path, RF, data, 100, (unsigned) size - 50, 0) == 50 && is_pattern(data, size - 50, 50));

	free(data);
}

static int lists(const char* path, const char* name)
{
	char names[1024];
	ssize_t length = listxattr(path, names, sizeof names, 0);
	for (ssize_t i = 0; i < length; i += strlen(names + i) + 1)
		if (strcmp(names + i, name) == 0)
			return 1;
	return 0;
}

static int count_files(DIR* dir)
{
	int count = 0;
	struct dirent* entry;
	rewinddir(dir);
	while ((entry = readdir(dir)) != NULL)
		if (strcmp(entry->d_name, "large.txt") == 0 || strcmp(entry->d_name, "small.txt") == 0 || strcmp(entry->d_name, "folder") == 0)
			count++;
	return count;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc != 2)
	{
		fprintf(stderr, "usage: %s <hfs-large-fork-test.dmg>\n", argv[0]);
		return 2;
	}
	const char* const attach[] = { "hdiutil", "attach", "-nobrowse", "-readonly", "-quiet", argv[1], NULL };
	const char* const detach[] = { "hdiutil", "detach", "-quiet", VOLUME, NULL };
	for (int i = 0; i < 2; i++)
	{
		struct stat st;
		if (hdiutil(attach) != 0)
		{
			printf("FAIL cannot attach the image\n");
			return 1;
		}
		check_fork(VOLUME "/large.txt", 100000);
		check_fork(VOLUME "/small.txt", 300);
		unsigned char info[32] = { 0 };
		CHECK(getxattr(VOLUME "/large.txt", FI, info, sizeof info, 0, 0) == 32 && memcmp(info, "TEXTttxt", 8) == 0);
		CHECK(lists(VOLUME "/large.txt", FI) && lists(VOLUME "/large.txt", RF));
		CHECK(getxattr(VOLUME "/small.txt", FI, info, sizeof info, 0, 0) == -1 && errno == ENOATTR);
		CHECK(!lists(VOLUME "/small.txt", FI) && lists(VOLUME "/small.txt", RF));

		DIR* dir = opendir(VOLUME);
		CHECK(dir != NULL);
		CHECK(count_files(dir) == 3);
		CHECK(hdiutil(detach) != 0);
		CHECK(count_files(dir) == 3);
		CHECK(stat(VOLUME "/folder/inside.txt", &st) == 0 && st.st_size == 7);
		closedir(dir);
		CHECK(hdiutil(detach) == 0);
		CHECK(stat(VOLUME "/large.txt", &st) == -1 && errno == ENOENT);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
