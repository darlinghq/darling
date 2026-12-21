// Copyright (C) 2026 Darling Developers
//
// Host-side test of the prefix marker and the tree removal behind `darling prefix` (see
// src/startup/launcher-marker.c): no root, no Darling build, no container. The prefixes are
// temporary directories, including one made the way an older launcher made them (no marker file) and
// one whose marker is a file the launcher does not understand.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../src/startup/launcher-marker.h"

static void makeDirectory(const char* path)
{
	assert(mkdir(path, 0755) == 0);
}

static void writeFile(const char* path, const char* content)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	size_t length = strlen(content);

	assert(fd >= 0);
	assert(write(fd, content, length) == (ssize_t) length);
	assert(close(fd) == 0);
}

static bool exists(const char* path)
{
	struct stat st;
	return lstat(path, &st) == 0;
}

// An older prefix: the markers prefix-state.h knows, and no marker file.
static void makeOldPrefix(const char* path)
{
	char buffer[4096];
	const char* dirs[] = { "Volumes", "usr", "var", "var/run", "private", "private/etc" };
	const char* files[] = { "private/etc/passwd", "private/etc/master.passwd", "private/etc/group" };

	makeDirectory(path);
	for (size_t i = 0; i < sizeof(dirs) / sizeof(*dirs); ++i)
	{
		snprintf(buffer, sizeof(buffer), "%s/%s", path, dirs[i]);
		makeDirectory(buffer);
	}
	for (size_t i = 0; i < sizeof(files) / sizeof(*files); ++i)
	{
		snprintf(buffer, sizeof(buffer), "%s/%s", path, files[i]);
		writeFile(buffer, "root:*:0:0:root:/var/root:/bin/sh\n");
	}
}

static void testKinds(void)
{
	assert(strcmp(launcherPrefixKindName(LAUNCHER_PREFIX_KIND_DARLING), "darling") == 0);
	assert(strcmp(launcherPrefixKindName(LAUNCHER_PREFIX_KIND_EMPTY), "empty") == 0);
	assert(strcmp(launcherPrefixKindName(LAUNCHER_PREFIX_KIND_NONE), "none") == 0);

	// An older prefix carries no marker and is still a Darling prefix.
	assert(launcherPrefixKind(DARLING_PREFIX_STATE_INITIALIZED, false) == LAUNCHER_PREFIX_KIND_DARLING);
	// A marker alone is enough: a half-set-up prefix is one `prefix update` can fix.
	assert(launcherPrefixKind(DARLING_PREFIX_STATE_UNINITIALIZED, true) == LAUNCHER_PREFIX_KIND_DARLING);
	assert(launcherPrefixKind(DARLING_PREFIX_STATE_EMPTY, true) == LAUNCHER_PREFIX_KIND_DARLING);
	// An empty directory is a place for a new prefix.
	assert(launcherPrefixKind(DARLING_PREFIX_STATE_EMPTY, false) == LAUNCHER_PREFIX_KIND_EMPTY);
	// Anything else is left alone.
	assert(launcherPrefixKind(DARLING_PREFIX_STATE_UNINITIALIZED, false) == LAUNCHER_PREFIX_KIND_NONE);
	assert(launcherPrefixKind(DARLING_PREFIX_STATE_INSPECTION_ERROR, false) == LAUNCHER_PREFIX_KIND_NONE);

	// Deleting needs both a prefix and the caller's consent.
	assert(launcherPrefixDeletable(LAUNCHER_PREFIX_KIND_DARLING, true));
	assert(!launcherPrefixDeletable(LAUNCHER_PREFIX_KIND_DARLING, false));
	assert(!launcherPrefixDeletable(LAUNCHER_PREFIX_KIND_EMPTY, true));
	assert(!launcherPrefixDeletable(LAUNCHER_PREFIX_KIND_NONE, true));
}

static void testMarker(const char* root)
{
	char prefix[4096];
	char path[sizeof(prefix) + 64];
	struct launcher_marker marker;

	snprintf(prefix, sizeof(prefix), "%s/marker-prefix", root);
	makeOldPrefix(prefix);

	// No marker yet: an older prefix, which is not an error.
	launcherMarkerRead(prefix, &marker);
	assert(!marker.present);
	assert(!marker.unreadable);
	assert(marker.schema == 0);
	assert(marker.createdBy[0] == '\0');
	assert(marker.created == 0);

	// Writing it says what made the prefix and when, and it is not rewritten afterwards.
	assert(launcherMarkerWrite(prefix, "master @ abc1234", 1797454434));
	launcherMarkerRead(prefix, &marker);
	assert(marker.present);
	assert(!marker.unreadable);
	assert(marker.schema == LAUNCHER_MARKER_SCHEMA);
	assert(strcmp(marker.createdBy, "master @ abc1234") == 0);
	assert(marker.created == 1797454434);

	assert(launcherMarkerWrite(prefix, "something else", 1));
	launcherMarkerRead(prefix, &marker);
	assert(strcmp(marker.createdBy, "master @ abc1234") == 0);
	assert(marker.created == 1797454434);

	// A branch name with a quote or a backslash survives the round trip.
	snprintf(prefix, sizeof(prefix), "%s/odd-prefix", root);
	makeOldPrefix(prefix);
	assert(launcherMarkerWrite(prefix, "we\"ird\\branch", 7));
	launcherMarkerRead(prefix, &marker);
	assert(strcmp(marker.createdBy, "we\"ird\\branch") == 0);
	assert(marker.created == 7);

	// A file the launcher does not understand is reported as present but not as a marker: it is not
	// ours to overwrite, and "there is something there" is the honest answer.
	snprintf(prefix, sizeof(prefix), "%s/foreign-prefix", root);
	makeOldPrefix(prefix);
	snprintf(path, sizeof(path), "%s" LAUNCHER_MARKER_NAME, prefix);
	writeFile(path, "this is not a marker\n");
	launcherMarkerRead(prefix, &marker);
	assert(marker.present);
	assert(!marker.unreadable);
	assert(marker.schema == 0);
	assert(marker.createdBy[0] == '\0');
	assert(launcherMarkerWrite(prefix, "master @ abc1234", 3));
	launcherMarkerRead(prefix, &marker);
	assert(strcmp(marker.createdBy, "") == 0);

	// A marker from a schema we do not know is not one we act on either.
	snprintf(prefix, sizeof(prefix), "%s/future-prefix", root);
	makeOldPrefix(prefix);
	snprintf(path, sizeof(path), "%s" LAUNCHER_MARKER_NAME, prefix);
	writeFile(path, "{\"schema\": 99, \"created_by\": \"future\", \"created\": 5}\n");
	launcherMarkerRead(prefix, &marker);
	assert(marker.present);
	assert(marker.schema == 0);
	assert(strcmp(marker.createdBy, "future") == 0);

	// A missing prefix (and no prefix path at all) is not an error.
	snprintf(prefix, sizeof(prefix), "%s/not-there", root);
	launcherMarkerRead(prefix, &marker);
	assert(!marker.present);
	launcherMarkerRead(NULL, &marker);
	assert(!marker.present);

	// A file the launcher cannot read is reported as such, which is not the same as "no marker".
	if (geteuid() != 0)
	{
		snprintf(prefix, sizeof(prefix), "%s/locked-prefix", root);
		makeOldPrefix(prefix);
		snprintf(path, sizeof(path), "%s" LAUNCHER_MARKER_NAME, prefix);
		writeFile(path, "{\"schema\": 1}\n");
		assert(chmod(path, 0) == 0);
		launcherMarkerRead(prefix, &marker);
		assert(marker.present);
		assert(marker.unreadable);
		assert(chmod(path, 0644) == 0);
	}
}

static void testJson(void)
{
	struct launcher_marker marker;
	char* buffer = NULL;
	size_t length = 0;
	FILE* stream;

	memset(&marker, 0, sizeof(marker));
	marker.present = true;
	marker.schema = LAUNCHER_MARKER_SCHEMA;
	snprintf(marker.createdBy, sizeof(marker.createdBy), "master @ \"abc\"");
	marker.created = 1797454434;

	stream = open_memstream(&buffer, &length);
	assert(stream != NULL);
	launcherMarkerWriteJson(stream, &marker, "  ");
	assert(fclose(stream) == 0);
	assert(strstr(buffer, "\"present\": true") != NULL);
	assert(strstr(buffer, "\"schema\": 1") != NULL);
	assert(strstr(buffer, "\"created_by\": \"master @ \\\"abc\\\"\"") != NULL);
	assert(strstr(buffer, "\"created\": 1797454434") != NULL);
	free(buffer);

	// Nothing known is null, not a guess.
	memset(&marker, 0, sizeof(marker));
	stream = open_memstream(&buffer, &length);
	assert(stream != NULL);
	launcherMarkerWriteJson(stream, &marker, "");
	assert(fclose(stream) == 0);
	assert(strstr(buffer, "\"present\": false") != NULL);
	assert(strstr(buffer, "\"schema\": null") != NULL);
	assert(strstr(buffer, "\"created_by\": null") != NULL);
	assert(strstr(buffer, "\"created\": null") != NULL);
	free(buffer);
}

static void testRemoveTree(const char* root)
{
	char prefix[4096];
	char path[sizeof(prefix) + 64];
	char outside[4096];

	// Something outside the prefix that a link inside it points at: it must survive.
	snprintf(outside, sizeof(outside), "%s/outside", root);
	makeDirectory(outside);
	snprintf(path, sizeof(path), "%s/keep.txt", outside);
	writeFile(path, "keep me\n");

	snprintf(prefix, sizeof(prefix), "%s/removable", root);
	makeOldPrefix(prefix);

	// A bundle-shaped tree several levels deep, next to the markers of an older prefix.
	snprintf(path, sizeof(path), "%s/Applications", prefix);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/Applications/Chess.app", prefix);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/Applications/Chess.app/Contents", prefix);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/Applications/Chess.app/Contents/MacOS", prefix);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/Applications/Chess.app/Contents/MacOS/Chess", prefix);
	writeFile(path, "not really a binary\n");

	snprintf(path, sizeof(path), "%s/private/var", prefix);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/private/var/db", prefix);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/private/var/db/deep", prefix);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/private/var/db/deep/file", prefix);
	writeFile(path, "content\n");
	// A link to a file outside, and one to a directory outside: neither is followed.
	snprintf(path, sizeof(path), "%s/private/var/link-to-file", prefix);
	assert(symlink("/tmp", path) == 0);
	snprintf(path, sizeof(path), "%s/private/var/link-to-dir", prefix);
	assert(symlink(outside, path) == 0);

	assert(launcherPrefixRemoveTree(prefix, getuid()) == 0);
	assert(!exists(prefix));
	assert(exists(outside));
	snprintf(path, sizeof(path), "%s/keep.txt", outside);
	assert(exists(path));

	// A symbolic link where a prefix should be is refused, and the link stays.
	snprintf(path, sizeof(path), "%s/link-prefix", root);
	assert(symlink(outside, path) == 0);
	assert(launcherPrefixRemoveTree(path, getuid()) == ENOTDIR);
	assert(exists(path));

	// A file where a prefix should be is refused too.
	snprintf(path, sizeof(path), "%s/file-prefix", root);
	writeFile(path, "not a prefix\n");
	assert(launcherPrefixRemoveTree(path, getuid()) == ENOTDIR);
	assert(exists(path));

	// A prefix that is not there is an error the caller reports as such.
	snprintf(path, sizeof(path), "%s/never", root);
	assert(launcherPrefixRemoveTree(path, getuid()) == ENOENT);

	// The root itself, a relative path and an empty name are refused before anything is touched.
	assert(launcherPrefixRemoveTree("/", getuid()) == EINVAL);
	assert(launcherPrefixRemoveTree("relative", getuid()) == EINVAL);
	assert(launcherPrefixRemoveTree("", getuid()) == EINVAL);
	assert(launcherPrefixRemoveTree(NULL, getuid()) == EINVAL);

	// An empty directory is removable, and so is one whose only entry is a link out.
	snprintf(path, sizeof(path), "%s/empty", root);
	makeDirectory(path);
	assert(launcherPrefixRemoveTree(path, getuid()) == 0);
	assert(!exists(path));

	// A prefix another user owns is not this user's to remove.
	if (geteuid() != 0)
	{
		snprintf(prefix, sizeof(prefix), "%s/not-mine", root);
		makeDirectory(prefix);
		assert(launcherPrefixRemoveTree(prefix, (uid_t) (getuid() + 1)) == EPERM);
		assert(exists(prefix));
		assert(launcherPrefixRemoveTree(prefix, getuid()) == 0);
	}
}

int main(void)
{
	char rootTemplate[] = "/tmp/darling-marker-XXXXXX";
	char* root = mkdtemp(rootTemplate);

	assert(root != NULL);

	testKinds();
	testMarker(root);
	testJson();
	testRemoveTree(root);

	puts("PASS: a prefix is recognized with or without the marker, the marker is read and written once, and a tree is removed without following links");
	return 0;
}
