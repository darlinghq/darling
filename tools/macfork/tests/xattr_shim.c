// SPDX-License-Identifier: GPL-3.0-only
// LD_PRELOAD shim for macfork_test.py, to stand in for failures that the test filesystem may not have:
// - fsetxattr fails with the errno in MF_ERRNO when the value is larger than MF_MAX bytes (a filesystem that refuses big or
//   any attributes);
// - close fails with EIO, after closing, for the file whose path ends with MF_CLOSE_FAIL (a write error that only close sees).
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

int fsetxattr(int fd, const char* name, const void* value, size_t size, int flags)
{
	static int (*real)(int, const char*, const void*, size_t, int);
	if (!real)
		real = (int (*)(int, const char*, const void*, size_t, int))dlsym(RTLD_NEXT, "fsetxattr");
	const char* err = getenv("MF_ERRNO");
	const char* max = getenv("MF_MAX");
	if (err && size > (size_t)atol(max ? max : "0"))
	{
		errno = atoi(err);
		return -1;
	}
	return real(fd, name, value, size, flags);
}

int close(int fd)
{
	static int (*real)(int);
	if (!real)
		real = (int (*)(int))dlsym(RTLD_NEXT, "close");
	const char* suffix = getenv("MF_CLOSE_FAIL");
	if (suffix)
	{
		char link[64];
		char path[4096];
		snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
		ssize_t n = readlink(link, path, sizeof path - 1);
		size_t len = strlen(suffix);
		if (n > 0 && (size_t)n >= len && memcmp(path + n - len, suffix, len) == 0)
		{
			real(fd);
			errno = EIO;
			return -1;
		}
	}
	return real(fd);
}
