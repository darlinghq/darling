// Copyright (C) 2026 Darling Developers
//
// Host-side test of the prefix mappings darpath makes (src/tools/darpath-map.c): no root, no
// Darling build and no container — the prefix is a temporary directory and the links are ordinary
// symbolic links. Build and run:
//
//     cc -std=gnu11 -Wall -Wextra -Werror -D_GNU_SOURCE -Isrc/tools tests/darpath/map.c src/tools/darpath-map.c -o /tmp/darpath-map-test
//     /tmp/darpath-map-test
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

#include "../../src/tools/darpath-map.h"

#define SYSTEM_ROOT "/Volumes/SystemRoot"

static void makeDirectory(const char* path)
{
	assert(mkdir(path, 0755) == 0);
}

static bool isLinkTo(const char* path, const char* target)
{
	char buffer[4096];
	ssize_t length = readlink(path, buffer, sizeof(buffer) - 1);

	if (length < 0)
		return false;
	buffer[length] = '\0';
	return strcmp(buffer, target) == 0;
}

static void testNameRules(void)
{
	enum darpath_map_error error;

	assert(darpathMapNameAllowed("Games", NULL));
	assert(darpathMapNameAllowed("my-stuff", NULL));
	assert(!darpathMapNameAllowed("", &error) && error == DARPATH_MAP_NAME_INVALID);
	assert(!darpathMapNameAllowed(".", &error) && error == DARPATH_MAP_NAME_INVALID);
	assert(!darpathMapNameAllowed("..", &error) && error == DARPATH_MAP_NAME_INVALID);
	assert(!darpathMapNameAllowed("a/b", &error) && error == DARPATH_MAP_NAME_INVALID);
	assert(!darpathMapNameAllowed(NULL, &error) && error == DARPATH_MAP_NAME_INVALID);
	// The image's own names are never a mapping's, or the guest's way to the host's root could be
	// shadowed by a user.
	assert(!darpathMapNameAllowed("SystemRoot", &error) && error == DARPATH_MAP_NAME_RESERVED);
	assert(!darpathMapNameAllowed("DarlingEmulatedDrive", &error) && error == DARPATH_MAP_NAME_RESERVED);
}

static void testTargetRules(void)
{
	// A host directory is a mapping's business; the host's root and the system directories are not.
	assert(darpathMapTargetAllowed("/home/user/Games"));
	assert(darpathMapTargetAllowed("/media/user/SteamLibrary"));
	assert(darpathMapTargetAllowed("/tmp/shared"));
	assert(darpathMapTargetAllowed("/usr/share/fonts"));
	assert(!darpathMapTargetAllowed("/"));
	assert(!darpathMapTargetAllowed("relative/path"));
	assert(!darpathMapTargetAllowed(NULL));
	assert(!darpathMapTargetAllowed("/dev"));
	assert(!darpathMapTargetAllowed("/dev/shm"));
	assert(!darpathMapTargetAllowed("/dev/random"));
	assert(!darpathMapTargetAllowed("/proc"));
	assert(!darpathMapTargetAllowed("/proc/self"));
	assert(!darpathMapTargetAllowed("/sys/kernel"));
	assert(!darpathMapTargetAllowed("/etc/passwd"));
	assert(!darpathMapTargetAllowed("/boot"));
	assert(!darpathMapTargetAllowed("/run/user/1000"));
	assert(!darpathMapTargetAllowed("/root"));
	// A directory whose name merely starts like one of them is not under it.
	assert(darpathMapTargetAllowed("/etcetera/games"));
	assert(darpathMapTargetAllowed("/developer/sdk"));
	assert(darpathMapTargetAllowed("/runme"));
}

static void testAddAndRemove(const char* prefix)
{
	char path[4096];
	FILE* stream;

	snprintf(path, sizeof(path), "%s/Volumes/Games", prefix);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Games", "/home/user/Games", false) == DARPATH_MAP_OK);
	assert(isLinkTo(path, SYSTEM_ROOT "/home/user/Games"));

	// Making the same mapping twice is not an error; changing it needs --force.
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Games", "/home/user/Games", false) == DARPATH_MAP_OK);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Games", "/media/other", false) == DARPATH_MAP_EXISTS);
	assert(isLinkTo(path, SYSTEM_ROOT "/home/user/Games"));
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Games", "/media/other", true) == DARPATH_MAP_OK);
	assert(isLinkTo(path, SYSTEM_ROOT "/media/other"));

	// The list is the mappings and nothing else.
	{
		char* buffer = NULL;
		size_t length = 0;

		stream = open_memstream(&buffer, &length);
		assert(stream != NULL);
		assert(darpathMapList(stream, prefix, SYSTEM_ROOT, false) == DARPATH_MAP_OK);
		assert(fclose(stream) == 0);
		assert(strcmp(buffer, "Games -> /media/other\n") == 0);
		free(buffer);

		buffer = NULL;
		length = 0;
		stream = open_memstream(&buffer, &length);
		assert(stream != NULL);
		assert(darpathMapList(stream, prefix, SYSTEM_ROOT, true) == DARPATH_MAP_OK);
		assert(fclose(stream) == 0);
		assert(strcmp(buffer, "[{\"name\": \"Games\", \"host_path\": \"/media/other\", \"target\": \"/Volumes/SystemRoot/media/other\"}]\n") == 0);
		free(buffer);
	}

	// Removing takes the link and nothing else; doing it twice is not a mapping's removal.
	assert(darpathMapRemove(prefix, SYSTEM_ROOT, "Games") == DARPATH_MAP_OK);
	assert(lstat(path, &(struct stat){0}) != 0);
	assert(darpathMapRemove(prefix, SYSTEM_ROOT, "Games") == DARPATH_MAP_NOT_A_MAPPING);

	// The image's own directories and the user's own links are never touched.
	snprintf(path, sizeof(path), "%s/Volumes/DarlingEmulatedDrive", prefix);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "DarlingEmulatedDrive", "/home/user", true) == DARPATH_MAP_NAME_RESERVED);
	assert(darpathMapRemove(prefix, SYSTEM_ROOT, "DarlingEmulatedDrive") == DARPATH_MAP_NOT_A_MAPPING);
	assert(lstat(path, &(struct stat){0}) == 0);

	snprintf(path, sizeof(path), "%s/Volumes/Mine", prefix);
	assert(symlink("/somewhere/else", path) == 0);
	assert(darpathMapRemove(prefix, SYSTEM_ROOT, "Mine") == DARPATH_MAP_NOT_A_MAPPING);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Mine", "/home/user", true) == DARPATH_MAP_EXISTS);
	assert(lstat(path, &(struct stat){0}) == 0);
	assert(unlink(path) == 0);

	// A real directory where a mapping would go is never replaced either.
	snprintf(path, sizeof(path), "%s/Volumes/Dir", prefix);
	makeDirectory(path);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Dir", "/home/user", true) == DARPATH_MAP_EXISTS);
	assert(lstat(path, &(struct stat){0}) == 0);
	assert(rmdir(path) == 0);

	// A target that is not a directory at all is still a mapping's business: it exists or it does
	// not, and the guest finds out when it looks.
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Later", "/home/user/not-there-yet", false) == DARPATH_MAP_OK);
	assert(darpathMapRemove(prefix, SYSTEM_ROOT, "Later") == DARPATH_MAP_OK);

	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "SystemRoot", "/home/user", false) == DARPATH_MAP_NAME_RESERVED);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Dev", "/dev", false) == DARPATH_MAP_TARGET_RESERVED);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Rel", "home/user", false) == DARPATH_MAP_TARGET_INVALID);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Root", "/", false) == DARPATH_MAP_TARGET_RESERVED);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Bad/Name", "/home/user", false) == DARPATH_MAP_NAME_INVALID);
}

static void testConversions(const char* prefix)
{
	char out[4096];

	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "Games", "/home/user/Games", false) == DARPATH_MAP_OK);
	assert(darpathMapAdd(prefix, SYSTEM_ROOT, "GamesDe", "/home/user/Games/de", false) == DARPATH_MAP_OK);

	// A host path under a mapping is named by the mapping, and the longest name wins.
	assert(darpathMapHostToGuest(prefix, SYSTEM_ROOT, "/home/user/Games/de/x/y", out, sizeof(out)));
	assert(strcmp(out, "/Volumes/GamesDe/x/y") == 0);
	assert(darpathMapHostToGuest(prefix, SYSTEM_ROOT, "/home/user/Games/de", out, sizeof(out)));
	assert(strcmp(out, "/Volumes/GamesDe") == 0);
	assert(darpathMapHostToGuest(prefix, SYSTEM_ROOT, "/home/user/Games", out, sizeof(out)));
	assert(strcmp(out, "/Volumes/Games") == 0);
	assert(darpathMapHostToGuest(prefix, SYSTEM_ROOT, "/home/user/Games/x/y", out, sizeof(out)));
	assert(strcmp(out, "/Volumes/Games/x/y") == 0);

	// Anything no mapping covers is not the mapping's business.
	assert(!darpathMapHostToGuest(prefix, SYSTEM_ROOT, "/home/user/Elsewhere", out, sizeof(out)));
	assert(!darpathMapHostToGuest(prefix, SYSTEM_ROOT, "/home/user/GamesX", out, sizeof(out)));
	assert(!darpathMapHostToGuest(prefix, SYSTEM_ROOT, "relative", out, sizeof(out)));

	assert(darpathMapGuestToHost(prefix, SYSTEM_ROOT, "/Volumes/Games/x/y", out, sizeof(out)));
	assert(strcmp(out, "/home/user/Games/x/y") == 0);
	assert(darpathMapGuestToHost(prefix, SYSTEM_ROOT, "/Volumes/Games", out, sizeof(out)));
	assert(strcmp(out, "/home/user/Games") == 0);

	// systemRoot is the host's root, not a mapping; the image's directories and anything without a
	// link are not mappings either.
	assert(!darpathMapGuestToHost(prefix, SYSTEM_ROOT, "/Volumes/SystemRoot/home/user", out, sizeof(out)));
	assert(!darpathMapGuestToHost(prefix, SYSTEM_ROOT, "/Volumes/DarlingEmulatedDrive/x", out, sizeof(out)));
	assert(!darpathMapGuestToHost(prefix, SYSTEM_ROOT, "/Volumes/Nothing/x", out, sizeof(out)));
	assert(!darpathMapGuestToHost(prefix, SYSTEM_ROOT, "/Volumes", out, sizeof(out)));
	assert(!darpathMapGuestToHost(prefix, SYSTEM_ROOT, "/Applications", out, sizeof(out)));

	assert(darpathMapRemove(prefix, SYSTEM_ROOT, "Games") == DARPATH_MAP_OK);
	assert(darpathMapRemove(prefix, SYSTEM_ROOT, "GamesDe") == DARPATH_MAP_OK);
}

static void testMissingPrefix(const char* root)
{
	char path[4096];

	// A prefix that was never started has no Volumes directory: mappings are refused, not created
	// behind the launcher's back.
	snprintf(path, sizeof(path), "%s/never-started", root);
	makeDirectory(path);
	assert(darpathMapAdd(path, SYSTEM_ROOT, "Games", "/home/user/Games", false) == DARPATH_MAP_PREFIX_MISSING);
	assert(darpathMapList(stdout, path, SYSTEM_ROOT, false) == DARPATH_MAP_PREFIX_MISSING);
	assert(!darpathMapHostToGuest(path, SYSTEM_ROOT, "/home/user/Games", path, sizeof(path)));

	snprintf(path, sizeof(path), "%s/not-there", root);
	assert(darpathMapAdd(path, SYSTEM_ROOT, "Games", "/home/user/Games", false) == DARPATH_MAP_PREFIX_MISSING);
}

int main(void)
{
	char rootTemplate[] = "/tmp/darpath-map-XXXXXX";
	char* root = mkdtemp(rootTemplate);
	char path[4096];

	assert(root != NULL);

	// A prefix as the image leaves it: Volumes with the two directories the image owns.
	snprintf(path, sizeof(path), "%s/prefix", root);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/prefix/Volumes", root);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/prefix/Volumes/SystemRoot", root);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/prefix/Volumes/DarlingEmulatedDrive", root);
	makeDirectory(path);
	snprintf(path, sizeof(path), "%s/prefix", root);

	testNameRules();
	testTargetRules();
	testAddAndRemove(path);
	testConversions(path);
	testMissingPrefix(root);

	puts("PASS: mappings are made, listed, converted and removed; the image's own entries and the system directories are refused");
	return 0;
}
