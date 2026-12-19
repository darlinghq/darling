/*
This file is part of Darling.

Copyright (C) 2026 Darling Developers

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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "launcher-marker.h"

// How deep the removal descends; a prefix is nothing like this deep, and a tree that is must be
// something else.
#define LAUNCHER_MARKER_MAX_DEPTH 64

// The largest marker the launcher writes or reads; anything longer is not one.
#define LAUNCHER_MARKER_MAX_BYTES 4096

const char* launcherPrefixKindName(enum launcher_prefix_kind kind)
{
	switch (kind)
	{
		case LAUNCHER_PREFIX_KIND_DARLING:
			return "darling";
		case LAUNCHER_PREFIX_KIND_EMPTY:
			return "empty";
		default:
			return "none";
	}
}

enum launcher_prefix_kind launcherPrefixKind(enum darling_prefix_state state, bool markerPresent)
{
	// A marker means this path is (or was) a Darling prefix, even when the rest of it is missing:
	// `darling prefix update` is what fixes such a prefix, so it has to be recognized as one.
	if (markerPresent)
		return LAUNCHER_PREFIX_KIND_DARLING;

	switch (state)
	{
		case DARLING_PREFIX_STATE_INITIALIZED:
			// The markers an older prefix carries, with no marker file: still a Darling prefix.
			return LAUNCHER_PREFIX_KIND_DARLING;
		case DARLING_PREFIX_STATE_EMPTY:
			return LAUNCHER_PREFIX_KIND_EMPTY;
		default:
			return LAUNCHER_PREFIX_KIND_NONE;
	}
}

bool launcherPrefixDeletable(enum launcher_prefix_kind kind, bool force)
{
	return kind == LAUNCHER_PREFIX_KIND_DARLING && force;
}

static bool markerPath(const char* prefix, char* out, size_t size)
{
	int length = snprintf(out, size, "%s" LAUNCHER_MARKER_NAME, prefix);

	return length > 0 && (size_t) length < size;
}

// The value of a JSON string field, with the escapes the writer produces undone. Returns false when
// the field is not there or not a string.
static bool jsonStringField(const char* text, const char* name, char* out, size_t size)
{
	char pattern[64];
	const char* at;
	size_t used = 0;

	snprintf(pattern, sizeof(pattern), "\"%s\"", name);
	at = strstr(text, pattern);
	if (at == NULL)
		return false;
	at += strlen(pattern);

	while (*at == ' ' || *at == ':' || *at == '\t')
		++at;
	if (*at != '"')
		return false;
	++at;

	while (*at != '\0' && *at != '"' && used + 1 < size)
	{
		if (*at == '\\' && (at[1] == '"' || at[1] == '\\'))
		{
			out[used++] = at[1];
			at += 2;
			continue;
		}
		out[used++] = *at++;
	}
	out[used] = '\0';
	return *at == '"';
}

// The value of a JSON number field, or `missing` when it is not there.
static long jsonNumberField(const char* text, const char* name, long missing)
{
	char pattern[64];
	const char* at;
	char* end = NULL;
	long value;

	snprintf(pattern, sizeof(pattern), "\"%s\"", name);
	at = strstr(text, pattern);
	if (at == NULL)
		return missing;
	at += strlen(pattern);

	while (*at == ' ' || *at == ':' || *at == '\t')
		++at;

	errno = 0;
	value = strtol(at, &end, 10);
	if (errno != 0 || end == at)
		return missing;
	return value;
}

void launcherMarkerRead(const char* prefix, struct launcher_marker* marker)
{
	char path[PATH_MAX];
	char text[LAUNCHER_MARKER_MAX_BYTES];
	FILE* file;
	size_t got;

	memset(marker, 0, sizeof(*marker));

	if (prefix == NULL || !markerPath(prefix, path, sizeof(path)))
		return;

	file = fopen(path, "r");
	if (file == NULL)
	{
		// Nothing there is the normal case for an older prefix; anything else is a file we cannot
		// read, which the caller has to know about rather than report as "no marker".
		marker->present = errno != ENOENT;
		marker->unreadable = errno != ENOENT;
		return;
	}

	marker->present = true;
	got = fread(text, 1, sizeof(text) - 1, file);
	if (ferror(file))
	{
		marker->unreadable = true;
		fclose(file);
		return;
	}
	fclose(file);
	text[got] = '\0';

	// A file we cannot make sense of stays present with schema 0: it is not ours to overwrite, and
	// saying "there is something there I do not understand" is more useful than "nothing there".
	marker->schema = (int) jsonNumberField(text, "schema", 0);
	if (marker->schema != LAUNCHER_MARKER_SCHEMA)
		marker->schema = 0;
	jsonStringField(text, "created_by", marker->createdBy, sizeof(marker->createdBy));
	marker->created = jsonNumberField(text, "created", 0);
}

bool launcherMarkerWrite(const char* prefix, const char* createdBy, long created)
{
	char path[PATH_MAX];
	char escaped[2 * sizeof(((struct launcher_marker*) 0)->createdBy)];
	FILE* file;
	size_t used = 0;

	if (prefix == NULL || !markerPath(prefix, path, sizeof(path)))
		return false;

	// Only the characters the writer escapes; a branch name and a commit hash have no others.
	if (createdBy != NULL)
	{
		for (const char* at = createdBy; *at != '\0' && used + 2 < sizeof(escaped); ++at)
		{
			if (*at == '"' || *at == '\\')
				escaped[used++] = '\\';
			escaped[used++] = *at;
		}
	}
	escaped[used] = '\0';

	// What made a prefix and when does not change, so an existing marker is left alone (also one we
	// do not understand: it is not ours).
	file = fopen(path, "r");
	if (file != NULL)
	{
		fclose(file);
		return true;
	}
	if (errno != ENOENT)
		return false;

	file = fopen(path, "w");
	if (file == NULL)
		return false;

	fprintf(file, "{\"schema\": %d, \"created_by\": \"%s\", \"created\": %ld}\n",
		LAUNCHER_MARKER_SCHEMA, escaped, created);

	if (fclose(file) != 0)
		return false;
	return true;
}

void launcherMarkerWriteJson(FILE* out, const struct launcher_marker* marker, const char* indent)
{
	if (indent == NULL)
		indent = "";

	fprintf(out, "%s\"marker\": {\n", indent);
	fprintf(out, "%s  \"present\": %s,\n", indent, marker->present ? "true" : "false");
	fprintf(out, "%s  \"unreadable\": %s,\n", indent, marker->unreadable ? "true" : "false");
	if (marker->schema != 0)
		fprintf(out, "%s  \"schema\": %d,\n", indent, marker->schema);
	else
		fprintf(out, "%s  \"schema\": null,\n", indent);
	fprintf(out, "%s  \"created_by\": ", indent);
	if (marker->createdBy[0] != '\0')
	{
		fputc('"', out);
		for (const char* at = marker->createdBy; *at != '\0'; ++at)
		{
			if (*at == '"' || *at == '\\')
				fputc('\\', out);
			fputc(*at, out);
		}
		fputc('"', out);
	}
	else
	{
		fputs("null", out);
	}
	fprintf(out, ",\n%s  \"created\": ", indent);
	if (marker->created > 0)
		fprintf(out, "%ld\n", marker->created);
	else
		fputs("null\n", out);
	fprintf(out, "%s}", indent);
}

// Whether `uid` may unlink `entry` from `parent`: in a directory with the sticky bit only the entry's
// owner or the directory's owner may (the same rule the launcher's launcherMayUnlink() applies to a
// work directory).
static bool mayUnlink(const struct stat* parent, const struct stat* entry, uid_t uid)
{
	if ((parent->st_mode & S_ISVTX) && parent->st_uid != uid && entry->st_uid != uid)
		return false;
	return true;
}

// Removes what is inside dirFd (which is on `dev`), then returns 0 or the first errno.
static int removeContents(int dirFd, dev_t dev, uid_t uid, int depth)
{
	struct stat parent;
	DIR* directory;
	struct dirent* entry;
	int result = 0;
	int listing;

	if (depth > LAUNCHER_MARKER_MAX_DEPTH)
		return ELOOP;
	if (fstat(dirFd, &parent) != 0)
		return errno;

	// A descriptor of its own, so that dirFd stays usable for the *at() calls below.
	listing = openat(dirFd, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (listing < 0)
		return errno;
	directory = fdopendir(listing);
	if (directory == NULL)
	{
		int error = errno;
		close(listing);
		return error;
	}

	errno = 0;
	while (result == 0 && (entry = readdir(directory)) != NULL)
	{
		struct stat st;
		char name[NAME_MAX + 1];

		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;
		if (strlen(entry->d_name) >= sizeof(name))
			continue;
		strcpy(name, entry->d_name);

		if (fstatat(dirFd, name, &st, AT_SYMLINK_NOFOLLOW) != 0)
		{
			result = errno;
			break;
		}
		if (!mayUnlink(&parent, &st, uid))
		{
			// Someone else's entry in a sticky directory: leave it and say so.
			result = EPERM;
			break;
		}

		if (S_ISDIR(st.st_mode))
		{
			int child;

			// One filesystem only: a mount point inside the prefix is not the launcher's to remove.
			if (st.st_dev != dev)
			{
				result = EXDEV;
				break;
			}

			child = openat(dirFd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
			if (child < 0)
			{
				result = errno;
				break;
			}
			result = removeContents(child, dev, uid, depth + 1);
			close(child);
			if (result != 0)
				break;

			if (unlinkat(dirFd, name, AT_REMOVEDIR) != 0)
				result = errno;
		}
		else if (unlinkat(dirFd, name, 0) != 0)
		{
			result = errno;
		}

		errno = 0;
	}

	if (result == 0 && errno != 0)
		result = errno;

	closedir(directory);
	return result;
}

int launcherPrefixRemoveTree(const char* path, uid_t uid)
{
	char parent[PATH_MAX];
	const char* slash;
	struct stat st;
	int parentFd;
	int result;

	if (path == NULL || path[0] != '/' || strlen(path) >= sizeof(parent))
		return EINVAL;

	// The prefix's parent and its own name, so that the prefix is removed through a descriptor
	// instead of a path the user could have replaced in the meantime.
	strcpy(parent, path);
	while (strlen(parent) > 1 && parent[strlen(parent) - 1] == '/')
		parent[strlen(parent) - 1] = '\0';
	slash = strrchr(parent, '/');
	if (slash == NULL || slash == parent)
		return EINVAL; // the root itself is not a prefix

	{
		char name[NAME_MAX + 1];
		size_t length = strlen(slash + 1);

		if (length == 0 || length >= sizeof(name))
			return EINVAL;
		memcpy(name, slash + 1, length + 1);
		parent[slash - parent] = '\0';

		parentFd = open(parent[0] != '\0' ? parent : "/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (parentFd < 0)
			return errno;

		if (fstatat(parentFd, name, &st, AT_SYMLINK_NOFOLLOW) != 0)
		{
			result = errno;
			close(parentFd);
			return result;
		}
		if (!S_ISDIR(st.st_mode))
		{
			// A symbolic link (or a file) where a prefix should be: not ours to follow or remove.
			close(parentFd);
			return ENOTDIR;
		}
		if (st.st_uid != uid)
		{
			close(parentFd);
			return EPERM;
		}

		{
			int prefixFd = openat(parentFd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
			if (prefixFd < 0)
			{
				result = errno;
				close(parentFd);
				return result;
			}
			result = removeContents(prefixFd, st.st_dev, uid, 0);
			close(prefixFd);
		}

		if (result == 0 && unlinkat(parentFd, name, AT_REMOVEDIR) != 0)
			result = errno;

		close(parentFd);
	}

	return result;
}
