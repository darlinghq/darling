/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * fsctl() and ffsctl() with FSIOC_SYNC_VOLUME (_IOW('A', 1, uint32_t)), the request behind sync_volume_np(): the
 * buffered data of the volume that holds the object is written out, and only that volume's.
 *  - a directory, a file and a symbolic link (followed) are accepted, with either flag or none (the flags are
 *    FSCTL_SYNC_FULLSYNC = 1 and FSCTL_SYNC_WAIT = 2), also through a descriptor;
 *  - ENOENT for a missing path and EBADF for a bad descriptor come first, EFAULT for a NULL data pointer next;
 *  - sync_volume_np() (libc) returns 0, or the error as its value, with errno left alone.
 * Every expected value was observed on macOS 26.7.3; the program also passes there.
 * The sync() system call is not used: on Linux the test harness checks this with strace (the guest has no way to see it).
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern int fsctl(const char* path, unsigned long request, void* data, unsigned int options);
extern int ffsctl(int fd, unsigned long request, void* data, unsigned int options);
extern int sync_volume_np(const char* path, int flags);

#define FSIOC_SYNC_VOLUME 0x80044101UL

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); failures++; } } while (0)

int main(void)
{
	char dir[] = "/tmp/fsctl-syncvol-XXXXXX";
	char file[256], link[256], missing[256];
	uint32_t flags;

	CHECK(mkdtemp(dir) != NULL);
	snprintf(file, sizeof(file), "%s/file", dir);
	snprintf(link, sizeof(link), "%s/link", dir);
	snprintf(missing, sizeof(missing), "%s/missing", dir);
	int wfd = open(file, O_CREAT | O_RDWR, 0644);
	CHECK(wfd >= 0 && write(wfd, "data", 4) == 4);
	CHECK(symlink("file", link) == 0);

	for (flags = 0; flags <= 3; flags++) {
		uint32_t value = flags;
		CHECK(fsctl(dir, FSIOC_SYNC_VOLUME, &value, 0) == 0);
		CHECK(fsctl(file, FSIOC_SYNC_VOLUME, &value, 0) == 0);
		CHECK(fsctl(link, FSIOC_SYNC_VOLUME, &value, 0) == 0);
		CHECK(fsctl("/", FSIOC_SYNC_VOLUME, &value, 0) == 0);
		CHECK(ffsctl(wfd, FSIOC_SYNC_VOLUME, &value, 0) == 0);
	}

	flags = 2;
	errno = 0;
	CHECK(fsctl(missing, FSIOC_SYNC_VOLUME, &flags, 0) == -1 && errno == ENOENT);
	errno = 0;
	CHECK(fsctl(missing, FSIOC_SYNC_VOLUME, NULL, 0) == -1 && errno == ENOENT);
	errno = 0;
	CHECK(fsctl(dir, FSIOC_SYNC_VOLUME, NULL, 0) == -1 && errno == EFAULT);
	errno = 0;
	CHECK(ffsctl(wfd, FSIOC_SYNC_VOLUME, NULL, 0) == -1 && errno == EFAULT);
	errno = 0;
	CHECK(ffsctl(-1, FSIOC_SYNC_VOLUME, &flags, 0) == -1 && errno == EBADF);

	// sync_volume_np: 0 on success, the error number itself (not -1) on failure
	errno = EPERM;
	CHECK(sync_volume_np(dir, 2) == 0 && errno == EPERM);
	CHECK(sync_volume_np(file, 3) == 0);
	CHECK(sync_volume_np(missing, 2) == ENOENT);

	// the data written is still there
	{
		char buffer[8] = { 0 };
		CHECK(pread(wfd, buffer, sizeof(buffer), 0) == 4 && memcmp(buffer, "data", 4) == 0);
	}

	close(wfd);
	unlink(link);
	unlink(file);
	rmdir(dir);
	if (failures == 0)
		printf("PASS fsctl_sync_volume\n");
	return failures ? 1 : 0;
}
