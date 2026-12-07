/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "launcher-workdir.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char workdirSuffix[] = ".workdir";
static const char privateName[] = "private";
// What overlayfs makes in its work directory (index only with index=on)
static const char* const overlayNames[] = { "work", "index" };

bool launcherMayUnlink(const struct stat* parent, const struct stat* entry, uid_t uid)
{
	// In a directory with the sticky bit an entry can only be removed by its owner or the directory's owner.
	if ((parent->st_mode & S_ISVTX) && parent->st_uid != uid && entry->st_uid != uid)
		return false;
	return true;
}

int launcherOpenWorkdir(const char* prefix, uid_t uid, int* parentFd, int* workFd, char* name, size_t nameSize, struct stat* st)
{
	char parent[4096];
	struct stat parentSt;
	size_t len = strlen(prefix);
	const char* slash;
	size_t baseLen;

	*parentFd = *workFd = -1;
	while (len > 1 && prefix[len - 1] == '/')
		len--;
	if (len == 0 || prefix[0] != '/' || len >= sizeof(parent))
		return EINVAL;
	memcpy(parent, prefix, len);
	parent[len] = '\0';
	slash = strrchr(parent, '/');
	baseLen = len - (size_t) (slash - parent) - 1;
	if (baseLen == 0 || baseLen + sizeof(workdirSuffix) > nameSize
		|| strcmp(slash + 1, ".") == 0 || strcmp(slash + 1, "..") == 0)
		return EINVAL;
	snprintf(name, nameSize, "%s%s", slash + 1, workdirSuffix);
	if (slash == parent)
		parent[1] = '\0';
	else
		parent[slash - parent] = '\0';

	*parentFd = open(parent, O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (*parentFd < 0)
		return errno;
	*workFd = openat(*parentFd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (*workFd < 0)
	{
		int error = errno == ELOOP || errno == ENOTDIR ? EPERM : errno;
		close(*parentFd);
		*parentFd = -1;
		return error;
	}
	if (fstat(*workFd, st) != 0 || !S_ISDIR(st->st_mode)
		|| !(st->st_uid == uid || (st->st_uid == 0 && !(st->st_mode & (S_IWGRP | S_IWOTH)))))
	{
		close(*workFd);
		close(*parentFd);
		*workFd = *parentFd = -1;
		return EPERM;
	}
	// Root empties a work directory of root's for a user who could remove the directory from its parent
	// (checked with the user's ids, which the caller has taken on): otherwise any root-owned directory
	// named "<something>.workdir" the user can reach would be emptied for them.
	if (faccessat(*parentFd, ".", W_OK | X_OK, AT_EACCESS) != 0 || fstat(*parentFd, &parentSt) != 0
		|| !launcherMayUnlink(&parentSt, st, uid))
	{
		close(*workFd);
		close(*parentFd);
		*workFd = *parentFd = -1;
		return EPERM;
	}
	return 0;
}

// The id of the mount the open file fd is on, or 0 where the kernel cannot tell (before Linux 5.8). A
// bind mount of a directory of the same filesystem has the same st_dev, but its own mount id.
static uint64_t mountOf(int fd)
{
#ifdef STATX_MNT_ID
	struct statx stx;

	if (statx(fd, "", AT_EMPTY_PATH, STATX_MNT_ID, &stx) == 0 && (stx.stx_mask & STATX_MNT_ID))
		return stx.stx_mnt_id;
#endif
	(void) fd;
	return 0;
}

// Opens the directory name of dirFd, which fstatat() found to be *expect, without following a link, and
// checks it is still that directory, on the mount mnt (unless that is 0).
static int openSubdir(int dirFd, const char* name, const struct stat* expect, uint64_t mnt)
{
	struct stat st;
	int fd = openat(dirFd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

	if (fd < 0 && errno == EACCES && expect->st_uid == geteuid() && geteuid() != 0)
	{
		// One of the caller's own directories without permissions (as overlayfs leaves its "work"
		// directory when the user ran it in a user namespace): give the owner access first.
		if (fchmodat(dirFd, name, S_IRWXU, 0) == 0)
			fd = openat(dirFd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	}
	if (fd < 0)
		return -1;
	if (fstat(fd, &st) != 0 || st.st_dev != expect->st_dev || st.st_ino != expect->st_ino)
	{
		close(fd);
		errno = EAGAIN;
		return -1;
	}
	if (mnt != 0 && mountOf(fd) != mnt)
	{
		close(fd);
		errno = EXDEV;
		return -1;
	}
	return fd;
}

static int removeContents(int dirFd, dev_t dev, uint64_t mnt)
{
	int firstError = 0;
	int listFd = dup(dirFd);
	DIR* dir;
	struct dirent* ent;

	if (listFd < 0)
		return errno;
	dir = fdopendir(listFd);
	if (dir == NULL)
	{
		int error = errno;
		close(listFd);
		return error;
	}

	while ((ent = readdir(dir)) != NULL)
	{
		struct stat st;
		int error = 0;

		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
			continue;
		if (fstatat(dirFd, ent->d_name, &st, AT_SYMLINK_NOFOLLOW) != 0)
			error = errno;
		else if (S_ISDIR(st.st_mode))
		{
			int sub;

			if (st.st_dev != dev)
				error = EXDEV;
			else if ((sub = openSubdir(dirFd, ent->d_name, &st, mnt)) < 0)
				error = errno;
			else
			{
				error = removeContents(sub, dev, mnt);
				close(sub);
				if (unlinkat(dirFd, ent->d_name, AT_REMOVEDIR) != 0 && error == 0)
					error = errno;
			}
		}
		else if (unlinkat(dirFd, ent->d_name, 0) != 0)
			error = errno;

		if (error == ENOENT)
			error = 0;
		if (error != 0 && firstError == 0)
			firstError = error;
	}
	closedir(dir);
	return firstError;
}

int launcherRemoveTreeContents(int dirFd)
{
	struct stat st;

	if (fstat(dirFd, &st) != 0)
		return errno;
	if (!S_ISDIR(st.st_mode))
		return ENOTDIR;
	return removeContents(dirFd, st.st_dev, mountOf(dirFd));
}

bool launcherIsOverlayDir(const struct stat* st, dev_t dev, uid_t owner)
{
	return S_ISDIR(st->st_mode) && st->st_uid == owner && !(st->st_mode & (S_IRWXG | S_IRWXO)) && st->st_dev == dev;
}

static bool isOverlayName(const char* name)
{
	for (size_t i = 0; i < sizeof(overlayNames) / sizeof(overlayNames[0]); i++)
	{
		if (strcmp(name, overlayNames[i]) == 0)
			return true;
	}
	return false;
}

// Opens name in dirFd if it is a directory that launcherIsOverlayDir() accepts. Returns the descriptor,
// -1 with errno 0 when there is nothing of that kind there (left to the user), or -1 with errno set.
static int openOverlayDir(int dirFd, const char* name, dev_t dev, uint64_t mnt, uid_t owner)
{
	struct stat st;

	if (fstatat(dirFd, name, &st, AT_SYMLINK_NOFOLLOW) != 0)
	{
		if (errno == ENOENT)
			errno = 0;
		return -1;
	}
	if (!launcherIsOverlayDir(&st, dev, owner))
	{
		errno = 0;
		return -1;
	}
	// The same directory (openSubdir() checks): only its owner could have changed its owner or mode since.
	return openSubdir(dirFd, name, &st, mnt);
}

// Removes the overlay directory name of dirFd (see openOverlayDir()) and all in it.
static int removeOverlayDir(int dirFd, const char* name, dev_t dev, uint64_t mnt, uid_t owner)
{
	int fd = openOverlayDir(dirFd, name, dev, mnt, owner);
	int error;

	if (fd < 0)
		return errno;
	error = removeContents(fd, dev, mnt);
	close(fd);
	if (unlinkat(dirFd, name, AT_REMOVEDIR) != 0 && errno != ENOENT && error == 0)
		error = errno;
	return error;
}

// darlingserver's "private": removed only when it holds nothing but overlayfs's directories.
static int removePrivate(int workFd, dev_t dev, uint64_t mnt, uid_t owner)
{
	int fd = openOverlayDir(workFd, privateName, dev, mnt, owner);
	int listFd, error = 0;
	DIR* dir;
	struct dirent* ent;
	bool onlyOverlay = true;

	if (fd < 0)
		return errno;
	listFd = dup(fd);
	dir = listFd >= 0 ? fdopendir(listFd) : NULL;
	if (dir == NULL)
	{
		error = errno;
		if (listFd >= 0)
			close(listFd);
		close(fd);
		return error;
	}
	while ((ent = readdir(dir)) != NULL)
	{
		struct stat st;

		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
			continue;
		if (!isOverlayName(ent->d_name) || fstatat(fd, ent->d_name, &st, AT_SYMLINK_NOFOLLOW) != 0
			|| !launcherIsOverlayDir(&st, dev, owner))
		{
			onlyOverlay = false;
			break;
		}
	}
	closedir(dir);

	if (onlyOverlay)
	{
		for (size_t i = 0; i < sizeof(overlayNames) / sizeof(overlayNames[0]); i++)
		{
			int e = removeOverlayDir(fd, overlayNames[i], dev, mnt, owner);

			if (e != 0 && error == 0)
				error = e;
		}
	}
	close(fd);
	if (onlyOverlay && error == 0 && unlinkat(workFd, privateName, AT_REMOVEDIR) != 0 && errno != ENOENT)
		error = errno;
	return error;
}

int launcherEmptyWorkdirOf(int workFd, const struct stat* st, uid_t uid, uid_t owner)
{
	uint64_t mnt = mountOf(workFd);
	int error;

	if (!S_ISDIR(st->st_mode) || (st->st_uid != uid && st->st_uid != owner))
		return EPERM;

	error = removePrivate(workFd, st->st_dev, mnt, owner);
	if (st->st_uid == owner)
	{
		// An older launcher's work directory (root's) was overlayfs's work directory itself.
		for (size_t i = 0; i < sizeof(overlayNames) / sizeof(overlayNames[0]); i++)
		{
			int e = removeOverlayDir(workFd, overlayNames[i], st->st_dev, mnt, owner);

			if (e != 0 && error == 0)
				error = e;
		}
	}
	return error;
}

int launcherEmptyWorkdir(int workFd, const struct stat* st, uid_t uid)
{
	return launcherEmptyWorkdirOf(workFd, st, uid, 0);
}

int launcherRemoveTree(int parentFd, const char* name)
{
	struct stat st;
	int fd, error;

	if (fstatat(parentFd, name, &st, AT_SYMLINK_NOFOLLOW) != 0)
		return errno == ENOENT ? 0 : errno;
	if (!S_ISDIR(st.st_mode))
		return unlinkat(parentFd, name, 0) == 0 || errno == ENOENT ? 0 : errno;
	fd = openSubdir(parentFd, name, &st, 0);
	if (fd < 0)
		return errno;
	error = removeContents(fd, st.st_dev, mountOf(fd));
	close(fd);
	if (unlinkat(parentFd, name, AT_REMOVEDIR) != 0 && errno != ENOENT && error == 0)
		error = errno;
	return error;
}
