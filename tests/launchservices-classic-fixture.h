// Copyright (C) 2026 Lubos Dolezel
//
// Shared by the guest tests of opening a classic Mac OS application through LaunchServices
// (launchservices-open-classic-application.c and .m). A classic application is a single file: Finder type
// 'APPL', code in the resource fork. The fixture is a 68k program that writes a 32-byte result file into its own
// folder, the default directory of a classic application, and exits (tests/m68k-classic/a5base1).
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#define FIXTURE_RESULT "A5BASE1.result"

static int fixture_failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fixture_failures++; } } while (0)

// The Finder information: file type and creator, then zeros (32 bytes, as the extended attribute holds them).
static int fixture_set_finder_type(const char *path, const char *type)
{
	unsigned char info[32];

	memset(info, 0, sizeof(info));
	memcpy(info, type, 4);
	memcpy(info + 4, "TEST", 4);
	return setxattr(path, "com.apple.FinderInfo", info, sizeof(info), 0, 0);
}

static int fixture_copy(const char *from, const char *to, int attribute)
{
	char buffer[65536];
	ssize_t n;
	int in = open(from, O_RDONLY), out = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0755);
	int ok = in >= 0 && out >= 0;

	while (ok && (n = read(in, buffer, sizeof(buffer))) > 0)
		if (attribute)
		{
			// The resource fork of a file is the extended attribute com.apple.ResourceFork.
			ok = setxattr(to, "com.apple.ResourceFork", buffer, n, 0, 0) == 0;
			break;
		}
		else if (write(out, buffer, n) != n)
			ok = 0;
	if (in >= 0)
		close(in);
	if (out >= 0)
		close(out);
	return ok ? 0 : -1;
}

// Makes the application "<dir>/<name>" from the fixture's (empty) data fork file and its resource fork file,
// of the Finder type given (NULL for none). With no_resources there is no resource fork. Returns 0 on success.
static int fixture_make(const char *dir, const char *name, const char *data, const char *rsrc, const char *type, int no_resources)
{
	char path[PATH_MAX];

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	if (fixture_copy(data, path, 0) != 0)
		return -1;
	if (!no_resources && fixture_copy(rsrc, path, 1) != 0)
		return -1;
	if (type != NULL && fixture_set_finder_type(path, type) != 0)
		return -1;
	return 0;
}

// Waits up to the given seconds for the result file of the fixture in dir; returns 1 if it is there and complete.
static int fixture_wait_result(const char *dir, int seconds)
{
	char path[PATH_MAX];
	struct stat st;

	snprintf(path, sizeof(path), "%s/%s", dir, FIXTURE_RESULT);
	for (int i = 0; i < seconds * 10; i++)
	{
		if (stat(path, &st) == 0 && st.st_size == 32)
		{
			char magic[4];
			int fd = open(path, O_RDONLY);
			int ok = fd >= 0 && read(fd, magic, 4) == 4 && memcmp(magic, "A5B1", 4) == 0;

			if (fd >= 0)
				close(fd);
			return ok;
		}
		usleep(100000);
	}
	return 0;
}

static int fixture_no_result(const char *dir, int seconds)
{
	char path[PATH_MAX];
	struct stat st;

	snprintf(path, sizeof(path), "%s/%s", dir, FIXTURE_RESULT);
	sleep(seconds);
	return stat(path, &st) != 0;
}

static void fixture_clear_result(const char *dir)
{
	char path[PATH_MAX];

	snprintf(path, sizeof(path), "%s/%s", dir, FIXTURE_RESULT);
	unlink(path);
}
