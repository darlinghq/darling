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

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "launcher-splitcache.h"

// The parts of darling-dyld's dyld3/shared-cache/dyld_cache_format.h (at d43be87d76) that
// dyld_cache_header_is_split() and the sub-cache checks of mapSplitSharedCache() read.
#define HDR_MAPPING_OFFSET 0x10      // dyld_cache_header::mappingOffset
#define HDR_UUID 0x58                // dyld_cache_header::uuid
#define HDR_SUBCACHE_OFFSET 0x188    // dyld_cache_header::subCacheArrayOffset
#define HDR_SUBCACHE_COUNT 0x18c     // dyld_cache_header::subCacheArrayCount
#define HDR_IMAGES_COUNT_SPLIT 0x1c4 // dyld_cache_header::imagesCountSplit
#define HDR_SPLIT_END 0x1c8          // header.mappingOffset must reach past imagesCountSplit
#define HDR_MAPPING_TABLE 0x138      // dyld_cache_header::mappingWithSlideOffset, then ...Count
#define HDR_SIZE 0x228               // sizeof(dyld_cache_header), which every file must hold (splitOpenFile)
#define MAPPING_SIZE 56              // sizeof(dyld_cache_mapping_and_slide_info): address, size, fileOffset, ...
#define MAPPING_MAX 16               // kDyldSplitMaxFileMappings
#define SUBCACHE_ENTRY_SIZE 56       // sizeof(dyld_subcache_entry): uuid[16], cacheVMOffset, fileSuffix[32]
#define SUBCACHE_SUFFIX 24
#define SUBCACHE_SUFFIX_SIZE 32
#define SUBCACHE_MAX 32              // kDyldSplitMaxSubCaches in SharedCacheRuntime.cpp

// dyld maps arm64e and arm64 split caches only (dyld2.cpp has no x86_64 split mapper).
static const char* const cacheNames[] = { "dyld_shared_cache_arm64e", "dyld_shared_cache_arm64" };

static uint32_t le32(const unsigned char* p) { return p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24; }

// Reads exactly `size` bytes at `offset`; false on a short file or an error.
static bool readAt(int fd, void* buf, size_t size, off_t offset) { return pread(fd, buf, size, offset) == (ssize_t) size; }

static uint64_t le64(const unsigned char* p) { return le32(p) | (uint64_t) le32(p + 4) << 32; }

// What splitLoadFileMappings() needs of a file of `length` bytes: a mapping table inside it, and every
// mapping inside it too.
static bool mappingsInFile(int fd, const unsigned char* header, uint64_t length)
{
	uint64_t offset = le32(header + HDR_MAPPING_TABLE);
	uint32_t count = le32(header + HDR_MAPPING_TABLE + 4);

	if (count == 0 || count > MAPPING_MAX || offset % 8 != 0 || offset > length || (uint64_t) count * MAPPING_SIZE > length - offset)
		return false;
	for (uint32_t i = 0; i < count; i++)
	{
		unsigned char m[MAPPING_SIZE];
		uint64_t size, fileOffset;

		if (!readAt(fd, m, sizeof(m), offset + (uint64_t) i * MAPPING_SIZE))
			return false;
		size = le64(m + 8);
		fileOffset = le64(m + 16);
		if (fileOffset > length || size > length - fileOffset)
			return false;
	}
	return true;
}

// Opens a regular file (not a link) that holds a whole header with dyld's magic and mappings inside it.
static int openCacheFile(const char* path, unsigned char* header, off_t* length)
{
	struct stat st;
	int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);

	if (fd < 0)
		return -1;
	if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= HDR_SIZE && readAt(fd, header, HDR_SIZE, 0)
		&& memcmp(header, "dyld_v1", 7) == 0 && mappingsInFile(fd, header, st.st_size))
	{
		*length = st.st_size;
		return fd;
	}
	close(fd);
	return -1;
}

// Whether `path` is a main file of a split cache whose every sub-cache file is there and belongs to it,
// which is what mapSplitSharedCache() needs to not stop the process.
static bool splitCacheUsable(const char* path)
{
	unsigned char header[HDR_SIZE];
	off_t length;
	int fd = openCacheFile(path, header, &length);
	bool ok = false;

	if (fd < 0)
		return false;

	uint32_t count = le32(header + HDR_SUBCACHE_COUNT);
	uint64_t tableOffset = le32(header + HDR_SUBCACHE_OFFSET);

	if (le32(header + HDR_MAPPING_OFFSET) < HDR_SPLIT_END || le32(header + HDR_IMAGES_COUNT_SPLIT) == 0
		|| count == 0 || count > SUBCACHE_MAX || tableOffset + (uint64_t) count * SUBCACHE_ENTRY_SIZE > (uint64_t) length)
		goto done;

	ok = true;
	for (uint32_t i = 0; i < count && ok; i++)
	{
		unsigned char entry[SUBCACHE_ENTRY_SIZE], sub[HDR_SIZE], suffix[SUBCACHE_SUFFIX_SIZE + 1];
		char subPath[PATH_MAX];
		off_t subLength;
		size_t n;
		int subFd;

		ok = false;
		if (!readAt(fd, entry, sizeof(entry), tableOffset + (uint64_t) i * SUBCACHE_ENTRY_SIZE))
			break;
		memcpy(suffix, entry + SUBCACHE_SUFFIX, SUBCACHE_SUFFIX_SIZE);
		suffix[SUBCACHE_SUFFIX_SIZE] = '\0';
		n = strlen((char*) suffix);
		if (n == 0 || n == SUBCACHE_SUFFIX_SIZE || strchr((char*) suffix, '/') != NULL
			|| snprintf(subPath, sizeof(subPath), "%s%s", path, suffix) >= (int) sizeof(subPath))
			break;
		subFd = openCacheFile(subPath, sub, &subLength);
		if (subFd < 0)
			break;
		close(subFd);
		// The entry's uuid must equal the sub-cache's own.
		ok = memcmp(entry, sub + HDR_UUID, 16) == 0;
	}

done:
	close(fd);
	return ok;
}

const char* launcherSplitCacheDir(const char* prefix, const char* current)
{
	if (current != NULL)
		return NULL;

	for (size_t i = 0; i < sizeof(cacheNames) / sizeof(cacheNames[0]); i++)
	{
		char path[PATH_MAX];

		if (snprintf(path, sizeof(path), "%s%s/%s", prefix, LAUNCHER_SPLIT_CACHE_GUEST_DIR, cacheNames[i]) >= (int) sizeof(path))
			continue;
		if (splitCacheUsable(path))
			return LAUNCHER_SPLIT_CACHE_GUEST_DIR;
	}
	return NULL;
}

int launcherSplitRebasedEnsure(const char* prefix)
{
	char path[PATH_MAX];
	char* slash;

	if (snprintf(path, sizeof(path), "%s/%s", prefix, LAUNCHER_SPLIT_REBASED_REL) >= (int) sizeof(path))
		return ENAMETOOLONG;

	for (slash = path + strlen(prefix) + 1; (slash = strchr(slash, '/')) != NULL; slash++)
	{
		*slash = '\0';
		if (mkdir(path, 0755) == 0)
		{
			if (chmod(path, 0755) != 0)
				return errno;
		}
		else if (errno != EEXIST)
			return errno;
		*slash = '/';
	}

	if (mkdir(path, 0700) != 0)
		return errno == EEXIST ? 0 : errno;
	return chmod(path, 0700) == 0 ? 0 : errno;
}
