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

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "launcher-tmp.h"

static bool plainAbsolutePath(const char* path)
{
	size_t length;

	if (path == NULL || path[0] != '/')
		return false;
	length = strlen(path);
	if (length > PATH_MAX / 2)
		return false;
	for (const char* c = path; *c; c++)
	{
		if ((unsigned char) *c < 0x20 || *c == 0x7f)
			return false;
	}
	for (const char* c = path; *c; )
	{
		const char* end = strchr(c + 1, '/');
		size_t part = end ? (size_t) (end - (c + 1)) : strlen(c + 1);

		if ((part == 1 && c[1] == '.') || (part == 2 && c[1] == '.' && c[2] == '.'))
			return false;
		if (!end)
			break;
		c = end;
	}
	return true;
}

bool launcherTmpDirAcceptable(const char* path, uid_t uid)
{
	struct stat st;
	int fd;
	bool ok;

	if (!plainAbsolutePath(path))
		return false;
	fd = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0)
		return false;
	ok = fstat(fd, &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == uid
		&& ((st.st_mode & (S_IWGRP | S_IWOTH)) == 0);
	close(fd);
	return ok;
}

const char* launcherChooseTmpDir(const char* tmpdirEnv, const char* buildDefault, uid_t uid)
{
	if (tmpdirEnv != NULL && launcherTmpDirAcceptable(tmpdirEnv, uid))
		return tmpdirEnv;
	if (buildDefault != NULL && buildDefault[0] != '\0' && launcherTmpDirAcceptable(buildDefault, uid))
		return buildDefault;
	return NULL;
}

bool launcherLinkPrefixTmp(const char* prefix, const char* dir)
{
	char target[PATH_MAX], current[PATH_MAX];
	struct stat st;
	int prefixFd, privateFd;
	bool ok = false;

	if (!plainAbsolutePath(dir) || snprintf(target, sizeof(target), "/Volumes/SystemRoot%s", dir) >= (int) sizeof(target))
		return false;

	prefixFd = open(prefix, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (prefixFd < 0)
		return false;
	privateFd = openat(prefixFd, "private", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	close(prefixFd);
	if (privateFd < 0)
		return false;

	if (fstatat(privateFd, "tmp", &st, AT_SYMLINK_NOFOLLOW) == 0)
	{
		if (S_ISLNK(st.st_mode))
		{
			ssize_t got = readlinkat(privateFd, "tmp", current, sizeof(current) - 1);

			if (got > 0 && (size_t) got == strlen(target) && memcmp(current, target, got) == 0)
			{
				close(privateFd);
				return true;
			}
			if (unlinkat(privateFd, "tmp", 0) != 0)
				goto done;
		}
		else if (S_ISDIR(st.st_mode))
		{
			// only an empty directory, which is what an unused prefix has
			if (unlinkat(privateFd, "tmp", AT_REMOVEDIR) != 0)
				goto done;
		}
		else
			goto done;
	}
	ok = symlinkat(target, privateFd, "tmp") == 0;
done:
	close(privateFd);
	return ok;
}

static bool openPrefixDirNoFollow(int* fd, const char* rel)
{
	char copy[PATH_MAX];
	char* saveptr = NULL;

	if (snprintf(copy, sizeof(copy), "%s", rel) >= (int) sizeof(copy))
		return false;
	for (char* part = strtok_r(copy, "/", &saveptr); part != NULL; part = strtok_r(NULL, "/", &saveptr))
	{
		int next = openat(*fd, part, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

		close(*fd);
		*fd = next;
		if (next < 0)
			return false;
	}
	return true;
}

bool launcherCreateCopyTmpDirs(const char* prefix)
{
	static const char* const parents[] = { "private", "private/var" };

	for (size_t i = 0; i < sizeof(parents) / sizeof(parents[0]); i++)
	{
		int fd = open(prefix, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		struct stat st;

		if (fd < 0 || !openPrefixDirNoFollow(&fd, parents[i]))
			return false;
		bool ok = fstat(fd, &st) == 0 && st.st_uid == geteuid() && mkdirat(fd, "tmp", 0700) == 0;
		close(fd);
		if (!ok)
			return false;
	}
	return true;
}

int launcherEnsureSharedTmpModes(const char* prefix, uid_t uid)
{
	static const char* const dirs[] = { "private/tmp", "private/var/tmp", "var/tmp" };
	int changed = 0;

	for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++)
	{
		struct stat st;
		int fd = open(prefix, O_RDONLY | O_DIRECTORY | O_CLOEXEC);

		if (fd < 0)
			return changed;
		if (!openPrefixDirNoFollow(&fd, dirs[i]))
			continue;
		if (fstat(fd, &st) == 0 && st.st_uid == uid && (st.st_mode & 07777) != 01777
			&& fchmod(fd, 01777) == 0)
			changed++;
		close(fd);
	}
	return changed;
}

//
// <prefix>/tmp and <prefix>/var as links to private/tmp and private/var
//

#define LINK_DEPTH_LIMIT 32
#define LINK_MOVE_LIMIT 65536

struct linkMoves
{
	char** from;
	char** to;
	size_t count;
};

// The first path component of rel is never followed: every step opens a directory relative to a
// descriptor with O_NOFOLLOW.
static int openRelDir(int base, const char* rel)
{
	int fd = dup(base);
	char copy[PATH_MAX];
	char* saveptr = NULL;

	if (fd < 0 || snprintf(copy, sizeof(copy), "%s", rel) >= (int) sizeof(copy))
	{
		if (fd >= 0)
			close(fd);
		return -1;
	}
	for (char* part = strtok_r(copy, "/", &saveptr); part != NULL; part = strtok_r(NULL, "/", &saveptr))
	{
		int next = openat(fd, part, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

		close(fd);
		fd = next;
		if (fd < 0)
			return -1;
	}
	return fd;
}

static bool sameLinkTarget(int a, int b, const char* name)
{
	char x[PATH_MAX], y[PATH_MAX];
	ssize_t n = readlinkat(a, name, x, sizeof(x) - 1);
	ssize_t m = readlinkat(b, name, y, sizeof(y) - 1);

	return n > 0 && n == m && memcmp(x, y, (size_t) n) == 0;
}

// Lists the names of a directory (without . and ..); NULL on failure. Ends with a NULL entry.
static char** listNames(int dirFd)
{
	int fd = dup(dirFd);
	DIR* dir = fd >= 0 ? fdopendir(fd) : NULL;
	char** names = NULL;
	size_t count = 0, capacity = 0;
	struct dirent* entry;

	if (dir == NULL)
	{
		if (fd >= 0)
			close(fd);
		return NULL;
	}
	rewinddir(dir);
	while ((entry = readdir(dir)) != NULL)
	{
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;
		if (count + 2 > capacity)
		{
			char** bigger = realloc(names, (capacity ? capacity * 2 : 64) * sizeof(char*));

			if (bigger == NULL)
				goto fail;
			names = bigger;
			capacity = capacity ? capacity * 2 : 64;
		}
		names[count] = strdup(entry->d_name);
		if (names[count] == NULL)
			goto fail;
		names[++count] = NULL;
	}
	closedir(dir);
	if (names == NULL)
		names = calloc(1, sizeof(char*));
	return names;
fail:
	closedir(dir);
	for (size_t i = 0; i < count; i++)
		free(names[i]);
	free(names);
	return NULL;
}

static void freeNames(char** names)
{
	for (size_t i = 0; names != NULL && names[i] != NULL; i++)
		free(names[i]);
	free(names);
}

// Whether everything in src can go into dst: a name that dst does not have, two directories that can be
// merged themselves, or two links with one target.
static bool canMerge(int src, int dst, int depth)
{
	char** names = listNames(src);
	bool ok = names != NULL && depth < LINK_DEPTH_LIMIT;

	for (size_t i = 0; ok && names[i] != NULL; i++)
	{
		struct stat s, d;

		if (fstatat(src, names[i], &s, AT_SYMLINK_NOFOLLOW) != 0)
			ok = false;
		else if (fstatat(dst, names[i], &d, AT_SYMLINK_NOFOLLOW) != 0)
			ok = errno == ENOENT;
		else if (S_ISDIR(s.st_mode) && S_ISDIR(d.st_mode))
		{
			int sub = openat(src, names[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
			int subDst = openat(dst, names[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

			ok = sub >= 0 && subDst >= 0 && canMerge(sub, subDst, depth + 1);
			if (sub >= 0)
				close(sub);
			if (subDst >= 0)
				close(subDst);
		}
		else
			ok = S_ISLNK(s.st_mode) && S_ISLNK(d.st_mode) && sameLinkTarget(src, dst, names[i]);
	}
	freeNames(names);
	return ok;
}

static bool noteMove(struct linkMoves* moves, const char* fromPath, const char* toPath)
{
	char** from, **to;

	if (moves->count >= LINK_MOVE_LIMIT)
		return false;
	from = realloc(moves->from, (moves->count + 1) * sizeof(char*));
	if (from == NULL)
		return false;
	moves->from = from;
	to = realloc(moves->to, (moves->count + 1) * sizeof(char*));
	if (to == NULL)
		return false;
	moves->to = to;
	moves->from[moves->count] = strdup(fromPath);
	moves->to[moves->count] = strdup(toPath);
	if (moves->from[moves->count] == NULL || moves->to[moves->count] == NULL)
		return false;
	moves->count++;
	return true;
}

// Moves what canMerge accepted. srcPath/dstPath are the paths relative to the prefix, for the undo log.
static bool mergeInto(int prefixFd, int src, int dst, const char* srcPath, const char* dstPath, struct linkMoves* moves)
{
	char** names = listNames(src);
	bool ok = names != NULL;

	for (size_t i = 0; ok && names[i] != NULL; i++)
	{
		char from[PATH_MAX], to[PATH_MAX];
		struct stat s, d;

		if (snprintf(from, sizeof(from), "%s/%s", srcPath, names[i]) >= (int) sizeof(from)
			|| snprintf(to, sizeof(to), "%s/%s", dstPath, names[i]) >= (int) sizeof(to))
		{
			ok = false;
			break;
		}
		if (fstatat(src, names[i], &s, AT_SYMLINK_NOFOLLOW) != 0)
			ok = false;
		else if (fstatat(dst, names[i], &d, AT_SYMLINK_NOFOLLOW) != 0)
		{
			// a rename keeps the inode: open files and bound sockets stay what they were
			ok = renameat(src, names[i], dst, names[i]) == 0 && noteMove(moves, from, to);
		}
		else if (S_ISDIR(s.st_mode))
		{
			int sub = openat(src, names[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
			int subDst = openat(dst, names[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

			ok = sub >= 0 && subDst >= 0 && mergeInto(prefixFd, sub, subDst, from, to, moves);
			if (sub >= 0)
				close(sub);
			if (subDst >= 0)
				close(subDst);
		}
		else
			ok = unlinkat(src, names[i], 0) == 0; // the equal link both have
	}
	freeNames(names);
	return ok;
}

// Removes the directories that merging emptied.
static bool pruneEmptyDirs(int dirFd, int depth)
{
	char** names = listNames(dirFd);
	bool ok = names != NULL && depth < LINK_DEPTH_LIMIT;

	for (size_t i = 0; ok && names[i] != NULL; i++)
	{
		int sub = openat(dirFd, names[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

		ok = sub >= 0 && pruneEmptyDirs(sub, depth + 1) && unlinkat(dirFd, names[i], AT_REMOVEDIR) == 0;
		if (sub >= 0)
			close(sub);
	}
	freeNames(names);
	return ok;
}

static void undoMoves(int prefixFd, struct linkMoves* moves)
{
	for (size_t i = moves->count; i > 0; i--)
		(void) renameat(prefixFd, moves->to[i - 1], prefixFd, moves->from[i - 1]);
}

static bool replaceWithLink(int prefixFd, const char* name, const char* target)
{
	struct stat st;
	struct linkMoves moves = { NULL, NULL, 0 };
	int src = -1, dst = -1;
	bool ok = false;

	if (fstatat(prefixFd, name, &st, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISDIR(st.st_mode))
		return false; // already a link, or not there, or something else that is not ours to change
	dst = openRelDir(prefixFd, target);
	src = openat(prefixFd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (src < 0 || dst < 0 || !canMerge(src, dst, 0))
		goto done;
	if (!mergeInto(prefixFd, src, dst, name, target, &moves))
	{
		undoMoves(prefixFd, &moves);
		goto done;
	}
	ok = pruneEmptyDirs(src, 0) && unlinkat(prefixFd, name, AT_REMOVEDIR) == 0
		&& symlinkat(target, prefixFd, name) == 0;
done:
	if (src >= 0)
		close(src);
	if (dst >= 0)
		close(dst);
	for (size_t i = 0; i < moves.count; i++)
	{
		free(moves.from[i]);
		free(moves.to[i]);
	}
	free(moves.from);
	free(moves.to);
	return ok;
}

int launcherLinkPrefixSystemDirs(const char* prefix)
{
	static const char* const links[][2] = { { "tmp", "private/tmp" }, { "var", "private/var" } };
	int fd = open(prefix, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	int changed = 0;

	if (fd < 0)
		return 0;
	for (size_t i = 0; i < sizeof(links) / sizeof(links[0]); i++)
	{
		if (replaceWithLink(fd, links[i][0], links[i][1]))
			changed++;
	}
	close(fd);
	return changed;
}
