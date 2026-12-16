/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "darpath-map.h"

// The names the system image itself puts in the prefix's /Volumes. SystemRoot is the guest's way to
// the host's root and must never be shadowed; DarlingEmulatedDrive belongs to the image.
static const char* const reservedNames[] = { "SystemRoot", "DarlingEmulatedDrive" };

// The host directories a mapping may not name: the guest reaches the host's root through systemRoot,
// and everything under these would let a program write where the prefix does not cover.
static const char* const reservedTargets[] = { "/dev", "/proc", "/sys", "/etc", "/boot", "/run", "/root" };

const char* darpathMapErrorMessage(enum darpath_map_error error)
{
	switch (error)
	{
		case DARPATH_MAP_OK:
			return "no error";
		case DARPATH_MAP_PREFIX_MISSING:
			return "the prefix's Volumes directory does not exist yet; start Darling once so that it is created";
		case DARPATH_MAP_NAME_INVALID:
			return "a mapping name is one path component, without '/' and neither '.' nor '..'";
		case DARPATH_MAP_NAME_RESERVED:
			return "that name belongs to the system image (SystemRoot, DarlingEmulatedDrive)";
		case DARPATH_MAP_TARGET_INVALID:
			return "a mapping names an absolute host directory other than '/'";
		case DARPATH_MAP_TARGET_RESERVED:
			return "that is a system directory the guest must not have as a mapping of its own (/dev, /proc, /sys, /etc, /boot, /run, /root)";
		case DARPATH_MAP_EXISTS:
			return "something is already there; use --force to replace a mapping";
		case DARPATH_MAP_NOT_A_MAPPING:
			return "that is not one of darpath's mappings, so it is not darpath's to remove";
		case DARPATH_MAP_TOO_LONG:
			return "the path is too long";
		default:
			return "the filesystem refused the operation";
	}
}

// If path is base or below it, sets *rest to the remainder ("" for base itself).
static bool underDirectory(const char* path, const char* base, const char** rest)
{
	size_t length = strlen(base);

	if (length == 0)
		return false;
	if (strncmp(path, base, length) != 0)
		return false;
	if (path[length] != '/' && path[length] != '\0')
		return false;

	*rest = path + length;
	return true;
}

bool darpathMapNameAllowed(const char* name, enum darpath_map_error* error)
{
	if (name == NULL || name[0] == '\0' || strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strchr(name, '/') != NULL)
	{
		if (error != NULL)
			*error = DARPATH_MAP_NAME_INVALID;
		return false;
	}

	for (size_t i = 0; i < sizeof(reservedNames) / sizeof(*reservedNames); ++i)
	{
		if (strcmp(name, reservedNames[i]) == 0)
		{
			if (error != NULL)
				*error = DARPATH_MAP_NAME_RESERVED;
			return false;
		}
	}

	if (error != NULL)
		*error = DARPATH_MAP_OK;
	return true;
}

bool darpathMapTargetAllowed(const char* hostPath)
{
	if (hostPath == NULL || hostPath[0] != '/')
		return false;
	// The host's root itself: the guest already has it as systemRoot.
	if (strcmp(hostPath, "/") == 0)
		return false;

	for (size_t i = 0; i < sizeof(reservedTargets) / sizeof(*reservedTargets); ++i)
	{
		const char* rest;

		if (underDirectory(hostPath, reservedTargets[i], &rest))
			return false;
	}

	return true;
}

// The path of the link a mapping of `name` lives at, or false when it does not fit.
static bool mappingLinkPath(const char* prefix, const char* name, char* out, size_t size)
{
	int length = snprintf(out, size, "%s/Volumes/%s", prefix, name);

	return length > 0 && (size_t) length < size;
}

// The target a mapping of `hostPath` carries, or false when it does not fit.
static bool mappingTarget(const char* systemRoot, const char* hostPath, char* out, size_t size)
{
	int length = snprintf(out, size, "%s%s", systemRoot, hostPath);

	return length > 0 && (size_t) length < size;
}

// Whether `target` is one of these links' targets, and the host path it names into *hostPath.
static bool mappingTargetHostPath(const char* systemRoot, const char* target, char* hostPath, size_t size)
{
	const char* rest;
	int length;

	if (!underDirectory(target, systemRoot, &rest))
		return false;
	// The guest's root is systemRoot itself; a link to it is not a mapping of a directory.
	if (rest[0] != '/')
		return false;

	length = snprintf(hostPath, size, "%s", rest);
	return length > 0 && (size_t) length < size;
}

enum darpath_map_error darpathMapAdd(const char* prefix, const char* systemRoot, const char* name,
	const char* hostPath, bool force)
{
	char volumes[PATH_MAX];
	char link[PATH_MAX];
	char target[PATH_MAX];
	char existing[PATH_MAX];
	struct stat st;
	ssize_t length;

	if (prefix == NULL || systemRoot == NULL)
		return DARPATH_MAP_IO;
	if (!darpathMapNameAllowed(name, NULL))
	{
		enum darpath_map_error error;
		darpathMapNameAllowed(name, &error);
		return error;
	}
	if (!darpathMapTargetAllowed(hostPath))
		return hostPath != NULL && hostPath[0] == '/' ? DARPATH_MAP_TARGET_RESERVED : DARPATH_MAP_TARGET_INVALID;

	snprintf(volumes, sizeof(volumes), "%s/Volumes", prefix);
	if (stat(volumes, &st) != 0 || !S_ISDIR(st.st_mode))
		return DARPATH_MAP_PREFIX_MISSING;

	if (!mappingLinkPath(prefix, name, link, sizeof(link)) || !mappingTarget(systemRoot, hostPath, target, sizeof(target)))
		return DARPATH_MAP_TOO_LONG;

	if (lstat(link, &st) == 0)
	{
		if (!S_ISLNK(st.st_mode))
			return DARPATH_MAP_EXISTS;

		// Only another mapping may be replaced, and only when asked to.
		length = readlink(link, existing, sizeof(existing) - 1);
		if (length < 0)
			return DARPATH_MAP_IO;
		existing[length] = '\0';

		if (strcmp(existing, target) == 0)
			return DARPATH_MAP_OK;

		if (!force)
			return DARPATH_MAP_EXISTS;

		{
			char ignored[PATH_MAX];
			if (!mappingTargetHostPath(systemRoot, existing, ignored, sizeof(ignored)))
				return DARPATH_MAP_EXISTS;
		}

		if (unlink(link) != 0)
			return DARPATH_MAP_IO;
	}
	else if (errno != ENOENT)
	{
		return DARPATH_MAP_IO;
	}

	if (symlink(target, link) != 0)
		return DARPATH_MAP_IO;

	return DARPATH_MAP_OK;
}

enum darpath_map_error darpathMapRemove(const char* prefix, const char* systemRoot, const char* name)
{
	char link[PATH_MAX];
	char target[PATH_MAX];
	char hostPath[PATH_MAX];
	struct stat st;
	ssize_t length;

	if (prefix == NULL || systemRoot == NULL)
		return DARPATH_MAP_IO;
	if (!darpathMapNameAllowed(name, NULL))
		return DARPATH_MAP_NOT_A_MAPPING;
	if (!mappingLinkPath(prefix, name, link, sizeof(link)))
		return DARPATH_MAP_TOO_LONG;

	if (lstat(link, &st) != 0 || !S_ISLNK(st.st_mode))
		return DARPATH_MAP_NOT_A_MAPPING;

	length = readlink(link, target, sizeof(target) - 1);
	if (length < 0)
		return DARPATH_MAP_IO;
	target[length] = '\0';

	// The image's own links and anything else the user made are not ours to remove.
	if (!mappingTargetHostPath(systemRoot, target, hostPath, sizeof(hostPath)))
		return DARPATH_MAP_NOT_A_MAPPING;

	if (unlink(link) != 0)
		return DARPATH_MAP_IO;

	return DARPATH_MAP_OK;
}

static void writeJsonString(FILE* out, const char* value)
{
	fputc('"', out);
	for (const char* p = value; *p != '\0'; ++p)
	{
		switch (*p)
		{
			case '"':
				fputs("\\\"", out);
				break;
			case '\\':
				fputs("\\\\", out);
				break;
			default:
				fputc(*p, out);
				break;
		}
	}
	fputc('"', out);
}

enum darpath_map_error darpathMapList(FILE* out, const char* prefix, const char* systemRoot, bool json)
{
	char volumes[PATH_MAX];
	struct stat st;
	DIR* directory;
	struct dirent* entry;
	bool first = true;

	if (out == NULL || prefix == NULL || systemRoot == NULL)
		return DARPATH_MAP_IO;

	snprintf(volumes, sizeof(volumes), "%s/Volumes", prefix);
	if (stat(volumes, &st) != 0 || !S_ISDIR(st.st_mode))
		return DARPATH_MAP_PREFIX_MISSING;

	directory = opendir(volumes);
	if (directory == NULL)
		return DARPATH_MAP_IO;

	if (json)
		fputs("[", out);

	while ((entry = readdir(directory)) != NULL)
	{
		char link[PATH_MAX];
		char target[PATH_MAX];
		char hostPath[PATH_MAX];
		ssize_t length;

		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;

		if (!mappingLinkPath(prefix, entry->d_name, link, sizeof(link)))
			continue;
		if (lstat(link, &st) != 0 || !S_ISLNK(st.st_mode))
			continue;

		length = readlink(link, target, sizeof(target) - 1);
		if (length < 0)
			continue;
		target[length] = '\0';

		if (!mappingTargetHostPath(systemRoot, target, hostPath, sizeof(hostPath)))
			continue;

		if (json)
		{
			if (!first)
				fputs(", ", out);
			fputs("{\"name\": ", out);
			writeJsonString(out, entry->d_name);
			fputs(", \"host_path\": ", out);
			writeJsonString(out, hostPath);
			fputs(", \"target\": ", out);
			writeJsonString(out, target);
			fputs("}", out);
		}
		else
		{
			fprintf(out, "%s -> %s\n", entry->d_name, hostPath);
		}

		first = false;
	}

	closedir(directory);

	if (json)
		fputs("]\n", out);

	return DARPATH_MAP_OK;
}

// The longest mapping that covers hostPath: a mapping of a directory holds everything below it, and
// the most specific name is the one a program would expect to see.
bool darpathMapHostToGuest(const char* prefix, const char* systemRoot, const char* hostPath, char* out, size_t size)
{
	char volumes[PATH_MAX];
	struct stat st;
	DIR* directory;
	struct dirent* entry;
	size_t bestLength = 0;

	if (prefix == NULL || systemRoot == NULL || hostPath == NULL || out == NULL || size == 0)
		return false;
	if (hostPath[0] != '/')
		return false;

	snprintf(volumes, sizeof(volumes), "%s/Volumes", prefix);
	if (stat(volumes, &st) != 0 || !S_ISDIR(st.st_mode))
		return false;

	directory = opendir(volumes);
	if (directory == NULL)
		return false;

	while ((entry = readdir(directory)) != NULL)
	{
		char link[PATH_MAX];
		char target[PATH_MAX];
		char mapped[PATH_MAX];
		const char* rest;
		ssize_t length;
		size_t mappedLength;

		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;

		if (!mappingLinkPath(prefix, entry->d_name, link, sizeof(link)))
			continue;
		if (lstat(link, &st) != 0 || !S_ISLNK(st.st_mode))
			continue;

		length = readlink(link, target, sizeof(target) - 1);
		if (length < 0)
			continue;
		target[length] = '\0';

		if (!mappingTargetHostPath(systemRoot, target, mapped, sizeof(mapped)))
			continue;
		if (!underDirectory(hostPath, mapped, &rest))
			continue;

		mappedLength = strlen(mapped);
		if (mappedLength < bestLength)
			continue;

		if (snprintf(out, size, "/Volumes/%s%s", entry->d_name, rest) >= (int) size)
			continue;

		bestLength = mappedLength;
	}

	closedir(directory);

	return bestLength != 0;
}

bool darpathMapGuestToHost(const char* prefix, const char* systemRoot, const char* guestPath, char* out, size_t size)
{
	char name[PATH_MAX];
	char link[PATH_MAX];
	char target[PATH_MAX];
	char hostPath[PATH_MAX];
	const char* rest;
	const char* slash;
	size_t nameLength;
	struct stat st;
	ssize_t length;

	if (prefix == NULL || systemRoot == NULL || guestPath == NULL || out == NULL || size == 0)
		return false;
	// Only the guest's /Volumes is a place for mappings; systemRoot itself is the host's root and is
	// handled by the conversion rules, not by a mapping.
	if (!underDirectory(guestPath, "/Volumes", &rest) || rest[0] != '/')
		return false;

	slash = strchr(rest + 1, '/');
	nameLength = slash != NULL ? (size_t) (slash - (rest + 1)) : strlen(rest + 1);
	if (nameLength == 0 || nameLength >= sizeof(name))
		return false;
	memcpy(name, rest + 1, nameLength);
	name[nameLength] = '\0';

	if (!mappingLinkPath(prefix, name, link, sizeof(link)))
		return false;
	if (lstat(link, &st) != 0 || !S_ISLNK(st.st_mode))
		return false;

	length = readlink(link, target, sizeof(target) - 1);
	if (length < 0)
		return false;
	target[length] = '\0';

	if (!mappingTargetHostPath(systemRoot, target, hostPath, sizeof(hostPath)))
		return false;

	if (snprintf(out, size, "%s%s", hostPath, slash != NULL ? slash : "") >= (int) size)
		return false;

	return true;
}
