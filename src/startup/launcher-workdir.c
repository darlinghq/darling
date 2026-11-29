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
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char workdirSuffix[] = ".workdir";
static const char privateName[] = "private";

int launcherOpenWorkdir(const char* prefix, uid_t uid, int* parentFd, int* workFd, char* name, size_t nameSize, struct stat* st)
{
	char parent[4096];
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
	return 0;
}

// Opens the directory name of dirFd, which fstatat() found to be *expect, without following a link, and
// checks it is still that directory.
static int openSubdir(int dirFd, const char* name, const struct stat* expect)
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
	return fd;
}

static int removeContents(int dirFd, dev_t dev)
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
			else if ((sub = openSubdir(dirFd, ent->d_name, &st)) < 0)
				error = errno;
			else
			{
				error = removeContents(sub, dev);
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
	return removeContents(dirFd, st.st_dev);
}

int launcherEmptyWorkdir(int workFd, const struct stat* st, uid_t uid)
{
	struct stat pst;
	int privFd, error;

	// A work directory of root's that nobody else can write to holds only what root made.
	if (st->st_uid == 0)
		return launcherRemoveTreeContents(workFd);
	if (st->st_uid != uid)
		return EPERM;

	// In one of the user's, only darlingserver's root-only directory is root's to remove.
	if (fstatat(workFd, privateName, &pst, AT_SYMLINK_NOFOLLOW) != 0)
		return errno == ENOENT ? 0 : errno;
	if (!S_ISDIR(pst.st_mode) || pst.st_uid != 0 || (pst.st_mode & (S_IRWXG | S_IRWXO)) || pst.st_dev != st->st_dev)
		return 0; // not root's: the user removes it
	privFd = openSubdir(workFd, privateName, &pst);
	if (privFd < 0)
		return errno;
	error = removeContents(privFd, pst.st_dev);
	close(privFd);
	if (unlinkat(workFd, privateName, AT_REMOVEDIR) != 0 && error == 0 && errno != ENOENT)
		error = errno;
	return error;
}

int launcherRemoveTree(int parentFd, const char* name)
{
	struct stat st;
	int fd, error;

	if (fstatat(parentFd, name, &st, AT_SYMLINK_NOFOLLOW) != 0)
		return errno == ENOENT ? 0 : errno;
	if (!S_ISDIR(st.st_mode))
		return unlinkat(parentFd, name, 0) == 0 || errno == ENOENT ? 0 : errno;
	fd = openSubdir(parentFd, name, &st);
	if (fd < 0)
		return errno;
	error = removeContents(fd, st.st_dev);
	close(fd);
	if (unlinkat(parentFd, name, AT_REMOVEDIR) != 0 && errno != ENOENT && error == 0)
		error = errno;
	return error;
}
