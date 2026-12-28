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

#include "launcher-timezone.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char marker[] = "/zoneinfo/";

bool launcherTimeZoneName(const char* localtimePath, const char* zoneDirectory, char* name, size_t size)
{
	char path[PATH_MAX], target[PATH_MAX], file[PATH_MAX];
	const char* zone = NULL;
	struct stat st;

	if (snprintf(path, sizeof(path), "%s", localtimePath) >= (int)sizeof(path))
		return false;

	for (int depth = 0; depth < 16 && zone == NULL; depth++)
	{
		const ssize_t length = readlink(path, target, sizeof(target) - 1);
		if (length <= 0 || length >= (ssize_t)sizeof(target) - 1)
			return false;
		target[length] = 0;

		if (target[0] != '/')
		{
			// relative to the directory of the link
			char* slash = strrchr(path, '/');
			const size_t directory = slash ? (size_t)(slash + 1 - path) : 0;
			if (directory + (size_t)length + 1 > sizeof(path))
				return false;
			memcpy(path + directory, target, (size_t)length + 1);
		}
		else
			memcpy(path, target, (size_t)length + 1);

		zone = strstr(path, marker);
	}
	if (zone == NULL)
		return false;
	zone += sizeof(marker) - 1;

	if (*zone == 0 || *zone == '/' || strstr(zone, "..") != NULL || strlen(zone) >= size)
		return false;
	if (snprintf(file, sizeof(file), "%s/%s", zoneDirectory, zone) >= (int)sizeof(file) ||
		stat(file, &st) != 0 || !S_ISREG(st.st_mode))
		return false;
	strcpy(name, zone);
	return true;
}

static bool linksTo(const char* path, const char* target)
{
	char current[PATH_MAX];
	const ssize_t length = readlink(path, current, sizeof(current));
	return length >= 0 && (size_t)length == strlen(target) && memcmp(current, target, (size_t)length) == 0;
}

// Makes the link in one step: a program never sees the prefix without it.
static int replaceLink(const char* path, const char* target)
{
	char temporary[PATH_MAX];

	if (snprintf(temporary, sizeof(temporary), "%s.darling-new", path) >= (int)sizeof(temporary))
	{
		errno = ENAMETOOLONG;
		return -1;
	}
	unlink(temporary);
	if (symlink(target, temporary) != 0)
		return -1;
	if (rename(temporary, path) != 0)
	{
		const int error = errno;
		unlink(temporary);
		errno = error;
		return -1;
	}
	return 0;
}

int launcherSetLocaltimeLink(const char* path, const char* record, const char* zone)
{
	char wanted[PATH_MAX], current[PATH_MAX];

	const int length = zone ? snprintf(wanted, sizeof(wanted), "%s/%s", LAUNCHER_ZONEINFO_DIR, zone) :
		snprintf(wanted, sizeof(wanted), "%s", LAUNCHER_HOST_LOCALTIME);
	if (length >= (int)sizeof(wanted))
	{
		errno = ENAMETOOLONG;
		return -1;
	}

	const ssize_t old = readlink(path, current, sizeof(current) - 1);
	if (old < 0 && errno != ENOENT && errno != EINVAL)
		return -1;
	if (old >= 0 || errno == EINVAL)
	{
		current[old > 0 ? old : 0] = 0;
		if (old < 0 || (strcmp(current, LAUNCHER_HOST_LOCALTIME) != 0 && !linksTo(record, current)))
		{
			// The user's own. The old record goes, or it would claim the link if the user came back to that zone.
			return unlink(record) != 0 && errno != ENOENT ? -1 : 0;
		}
		if (strcmp(current, wanted) == 0)
			return 0;
	}

	// The record first: without it the new link would count as the user's from the next start on.
	char previous[PATH_MAX];
	const ssize_t recorded = readlink(record, previous, sizeof(previous) - 1);
	if (replaceLink(record, wanted) != 0)
		return -1;
	if (replaceLink(path, wanted) != 0)
	{
		const int error = errno;
		if (recorded > 0)
		{
			previous[recorded] = 0;
			replaceLink(record, previous);
		}
		else
			unlink(record);
		errno = error;
		return -1;
	}
	return 0;
}
