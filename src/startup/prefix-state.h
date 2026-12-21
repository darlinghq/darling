/* Conservative classification of an existing prefix before initialization. */
#ifndef DARLING_PREFIX_STATE_H
#define DARLING_PREFIX_STATE_H

#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum darling_prefix_state {
	DARLING_PREFIX_STATE_EMPTY = 0,
	DARLING_PREFIX_STATE_INITIALIZED,
	DARLING_PREFIX_STATE_UNINITIALIZED,
	DARLING_PREFIX_STATE_INSPECTION_ERROR,
};

static inline bool darlingPrefixPathIsDirectory(const char* prefix, const char* suffix)
{
	char path[4096];
	int length = snprintf(path, sizeof(path), "%s/%s", prefix, suffix);
	struct stat st;
	return length > 0 && (size_t)length < sizeof(path) && lstat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static inline bool darlingPrefixPathIsRegularFile(const char* prefix, const char* suffix)
{
	char path[4096];
	int length = snprintf(path, sizeof(path), "%s/%s", prefix, suffix);
	struct stat st;
	return length > 0 && (size_t)length < sizeof(path) && lstat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* The prefix's var is a directory of its own (an older prefix) or the relative link to private/var that the guest
 * has on macOS and that the launcher puts in its place (launcherLinkPrefixSystemDirs). Any other link fails closed. */
static inline bool darlingPrefixVarIsUsable(const char* prefix)
{
	char path[4096], target[64];
	struct stat st;
	ssize_t length;

	if (darlingPrefixPathIsDirectory(prefix, "var"))
		return true;
	if (snprintf(path, sizeof(path), "%s/var", prefix) >= (int)sizeof(path) ||
		lstat(path, &st) != 0 || !S_ISLNK(st.st_mode))
		return false;
	length = readlink(path, target, sizeof(target) - 1);
	if (length < 0)
		return false;
	target[length] = '\0';
	return strcmp(target, "private/var") == 0 && darlingPrefixPathIsDirectory(prefix, "private/var");
}

static inline enum darling_prefix_state darlingClassifyPrefix(const char* prefix)
{
	DIR* directory = opendir(prefix);
	if (!directory)
		return DARLING_PREFIX_STATE_INSPECTION_ERROR;

	bool empty = true;
	struct dirent* entry;
	errno = 0;
	while ((entry = readdir(directory)) != NULL) {
		if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) {
			empty = false;
			break;
		}
	}
	if (errno != 0) {
		int error = errno;
		closedir(directory);
		errno = error;
		return DARLING_PREFIX_STATE_INSPECTION_ERROR;
	}
	closedir(directory);
	if (empty)
		return DARLING_PREFIX_STATE_EMPTY;

	/* These files/directories are created by setupPrefix and survive shutdown.
	 * Require each marker and its parent directories to be real filesystem
	 * nodes before accepting an existing non-empty prefix. */
	if (!darlingPrefixVarIsUsable(prefix) ||
		!darlingPrefixPathIsDirectory(prefix, "private") ||
		!darlingPrefixPathIsDirectory(prefix, "private/etc"))
		return DARLING_PREFIX_STATE_UNINITIALIZED;

	if (darlingPrefixPathIsDirectory(prefix, "Volumes") &&
		darlingPrefixPathIsDirectory(prefix, "usr") &&
		darlingPrefixPathIsDirectory(prefix, "var/run") &&
		darlingPrefixPathIsRegularFile(prefix, "private/etc/passwd") &&
		darlingPrefixPathIsRegularFile(prefix, "private/etc/master.passwd") &&
		darlingPrefixPathIsRegularFile(prefix, "private/etc/group"))
		return DARLING_PREFIX_STATE_INITIALIZED;

	return DARLING_PREFIX_STATE_UNINITIALIZED;
}

#endif
