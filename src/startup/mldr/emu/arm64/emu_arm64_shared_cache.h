// This file is part of Darling.
//
// Copyright (C) 2026 Lubos Dolezel
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

// The files of a dyld shared cache, as the loader and tools/darling-aot identify them.

#ifndef MLDR_EMU_ARM64_SHARED_CACHE_H
#define MLDR_EMU_ARM64_SHARED_CACHE_H

#include "emu_arm64_backend.h"
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// The start of dyld_cache_header and dyld_cache_mapping_info (dyld's dyld_cache_format.h, which also needs headers
// that not every host has). Each file of a cache has its own header; its first mapping is its code, with the header.
struct emu_arm64_shared_cache_header {
	char magic[16];
	uint32_t mapping_offset;
	uint32_t mapping_count;
	uint8_t unused[64];
	uint8_t uuid[16];
};
#ifdef __cplusplus
static_assert(sizeof(emu_arm64_shared_cache_header) == 0x68, "dyld_cache_header up to its uuid");
#else
_Static_assert(sizeof(struct emu_arm64_shared_cache_header) == 0x68, "dyld_cache_header up to its uuid");
#endif

struct emu_arm64_shared_cache_mapping {
	uint64_t address;
	uint64_t size;
	uint64_t file_offset;
	uint32_t max_protection;
	uint32_t initial_protection;
};

// Whether fd is a file of an arm64 shared cache. Fills in what identifies its code; address and size are those the
// cache was built for.
static inline bool emu_arm64_describe_shared_cache(int fd, struct darling_emu_arm64_image* image)
{
	static const char magic[16] = "dyld_v1   arm64";
	struct stat st;
	struct emu_arm64_shared_cache_header header;
	struct emu_arm64_shared_cache_mapping mapping;
	if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
		pread(fd, &header, sizeof(header), 0) != (ssize_t)sizeof(header) ||
		memcmp(header.magic, magic, sizeof(magic)) != 0 || header.mapping_count == 0 ||
		pread(fd, &mapping, sizeof(mapping), header.mapping_offset) != (ssize_t)sizeof(mapping) ||
		mapping.file_offset != 0 || mapping.size == 0 || mapping.size > (uint64_t)st.st_size)
		return false;
	memset(image, 0, sizeof(*image));
	image->address = mapping.address;
	image->size = mapping.size;
	memcpy(image->uuid, header.uuid, sizeof(image->uuid));
	image->cputype = 0x0100000c; // CPU_TYPE_ARM64
	image->inode = st.st_ino;
	image->file_size = (uint64_t)st.st_size;
	image->mtime_sec = st.st_mtim.tv_sec;
	image->mtime_nsec = st.st_mtim.tv_nsec;
	return true;
}

#endif
