// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#define _GNU_SOURCE
#include "iigs_os_host.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#ifdef __APPLE__

bool os_host_birth(int parent, const char *leaf, time_t *when)
{
	struct stat st;
	if (fstatat(parent, leaf, &st, AT_SYMLINK_NOFOLLOW) < 0 || st.st_birthtimespec.tv_sec <= 0)
		return false;
	*when = st.st_birthtimespec.tv_sec;
	return true;
}

int os_host_reserve(int fd, off_t offset, off_t size)
{
	struct stat st;
	if (fstat(fd, &st) < 0)
		return -1;
	fstore_t room = {.fst_flags = F_ALLOCATEALL, .fst_posmode = F_PEOFPOSMODE, .fst_length = offset + size - st.st_size};
	/* A file system that cannot do it keeps no promise either way. */
	return room.fst_length <= 0 || fcntl(fd, F_PREALLOCATE, &room) == 0 || errno == ENOTSUP || errno == EINVAL ? 0 : -1;
}

int os_host_rename_new(int from, const char *old_name, int to, const char *new_name)
{
	return renameatx_np(from, old_name, to, new_name, RENAME_EXCL);
}

ssize_t os_host_attribute(int fd, const char *name, void *value, size_t size)
{
	return fgetxattr(fd, name, size ? value : NULL, size, 0, 0);
}

int os_host_set_attribute(int fd, const char *name, const void *value, size_t size)
{
	/* APFS keeps stale tail bytes when shrinking com.apple.ResourceFork; removal is non-atomic on write failure. */
	if (strcmp(name, "com.apple.ResourceFork") == 0) {
		ssize_t existing = fgetxattr(fd, name, NULL, 0, 0, 0);
		if (existing < 0 && errno != ENOATTR)
			return -1;
		if (existing > 0 && (size_t)existing > size && fremovexattr(fd, name, 0) < 0 && errno != ENOATTR)
			return -1;
	}
	return fsetxattr(fd, name, value, size, 0, 0);
}

int os_host_remove_attribute(int fd, const char *name)
{
	return fremovexattr(fd, name, 0) == 0 || errno == ENOATTR || errno == ENOTSUP ? 0 : -1;
}

#else

bool os_host_birth(int parent, const char *leaf, time_t *when)
{
	struct statx sx;
	if (statx(parent, leaf, AT_SYMLINK_NOFOLLOW, STATX_BTIME, &sx) != 0 || !(sx.stx_mask & STATX_BTIME))
		return false;
	*when = (time_t)sx.stx_btime.tv_sec;
	return true;
}

int os_host_reserve(int fd, off_t offset, off_t size)
{
	return fallocate(fd, FALLOC_FL_KEEP_SIZE, offset, size);
}

int os_host_rename_new(int from, const char *old_name, int to, const char *new_name)
{
	return renameat2(from, old_name, to, new_name, RENAME_NOREPLACE);
}

/* Linux keeps the attributes of programs in a name space of their own. */
static const char *linux_name(const char *name, char buffer[64])
{
	(void)snprintf(buffer, 64, "user.%s", name);
	return buffer;
}

ssize_t os_host_attribute(int fd, const char *name, void *value, size_t size)
{
	char buffer[64];
	return fgetxattr(fd, linux_name(name, buffer), value, size);
}

int os_host_set_attribute(int fd, const char *name, const void *value, size_t size)
{
	char buffer[64];
	return fsetxattr(fd, linux_name(name, buffer), value, size, 0);
}

int os_host_remove_attribute(int fd, const char *name)
{
	char buffer[64];
	return fremovexattr(fd, linux_name(name, buffer)) == 0 || errno == ENODATA || errno == EOPNOTSUPP ? 0 : -1;
}

#endif

int os_host_unnamed(void)
{
	FILE *file = tmpfile();
	if (!file)
		return -1;
	int fd = fcntl(fileno(file), F_DUPFD_CLOEXEC, 0);
	int saved = errno;
	(void)fclose(file);
	errno = saved;
	return fd;
}
