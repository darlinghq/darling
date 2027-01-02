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

#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "slice_choice.h"
#include "dylinker_path.h"
#include "host_address.h"

#define PATH_SIZE 4096
// no program's load commands come near this
#define MAX_COMMANDS (1u << 20)

bool mldr_library_present(const char* path)
{
	if (strchr(path, '/') != NULL)
		return access(path, R_OK) == 0;
	void* handle = dlopen(path, RTLD_LAZY | RTLD_LOCAL);
	if (handle != NULL)
		dlclose(handle);
	return handle != NULL;
}

// The name in the slice's LC_LOAD_DYLINKER; false if it has none or cannot be read
static bool loader_name(int fd, uint64_t offset, char name[PATH_SIZE])
{
	uint32_t header[7];
	if (pread(fd, header, sizeof(header), offset) != sizeof(header))
		return false;
	const bool swap = header[0] == MH_CIGAM || header[0] == MH_CIGAM_64;
	if (!swap && header[0] != MH_MAGIC && header[0] != MH_MAGIC_64)
		return false;
#define HOST32(v) (swap ? __builtin_bswap32(v) : (uint32_t) (v))
	const bool wide = HOST32(header[0]) == MH_MAGIC_64;
	const uint32_t count = HOST32(header[4]), size = HOST32(header[5]);
	uint8_t* const commands = size <= MAX_COMMANDS ? malloc(size) : NULL;
	bool found = false;

	if (commands != NULL && pread(fd, commands, size, offset + (wide ? 32 : 28)) == (ssize_t) size)
	{
		for (uint32_t i = 0, at = 0; i < count && at + 12 <= size; i++)
		{
			uint32_t command[3];
			memcpy(command, commands + at, sizeof(command));
			const uint32_t length = HOST32(command[1]), start = HOST32(command[2]);
			if (length < 8 || length > size - at)
				break;
			if (HOST32(command[0]) == LC_LOAD_DYLINKER && start >= 12 && start < length)
			{
				const size_t n = strnlen((const char*) commands + at + start, length - start);
				if (n > 0 && n < PATH_SIZE)
				{
					memcpy(name, commands + at + start, n);
					name[n] = '\0';
					found = true;
				}
				break;
			}
			at += length;
		}
	}
#undef HOST32
	free(commands);
	return found;
}

enum mldr_slice_run mldr_slice_can_run(int fd, const struct mldr_fat_slice* slice, const struct mldr_install* install, char* why,
		size_t why_size)
{
	const char* const missing = install->missing_backend(slice->cputype);
	if (missing != NULL)
	{
		snprintf(why, why_size, "%s", missing);
		return MLDR_SLICE_CANNOT_RUN;
	}

	char name[PATH_SIZE], path[PATH_SIZE];
	if (!loader_name(fd, slice->offset, name))
	{
		uint32_t magic;
		// a static program needs no loader
		return pread(fd, &magic, sizeof(magic), slice->offset) == sizeof(magic) &&
				(magic == MH_MAGIC || magic == MH_CIGAM || magic == MH_MAGIC_64 || magic == MH_CIGAM_64)
			? MLDR_SLICE_RUNS : MLDR_SLICE_UNSEEN;
	}

	bool seen = false;
	for (size_t i = 0; i < MLDR_SLICE_ROOTS; i++)
	{
		if (install->roots[i] == NULL ||
				(size_t) snprintf(path, sizeof(path), "%s%s", install->roots[i], name) >= sizeof(path) ||
				access(path, R_OK) != 0)
			continue;
		if (mldr_file_has_arch(path, slice->cputype))
			return MLDR_SLICE_RUNS;
		seen = true;
		snprintf(why, why_size, "no dyld for it in %s", path);
	}
	return seen ? MLDR_SLICE_CANNOT_RUN : MLDR_SLICE_UNSEEN;
}

const char* mldr_arch_name(uint32_t cputype)
{
	switch (cputype)
	{
		case CPU_TYPE_POWERPC: return "ppc";
		case CPU_TYPE_X86: return "i386";
		case CPU_TYPE_X86_64: return "x86_64";
		case CPU_TYPE_ARM64: return "arm64";
		default: return "another architecture";
	}
}

bool mldr_loader_lacks_arch(const char* path, uint32_t cputype, char* why, size_t why_size)
{
	static const uint32_t known[] = { CPU_TYPE_POWERPC, CPU_TYPE_X86, CPU_TYPE_X86_64, CPU_TYPE_ARM64 };
	size_t used = 0;

	if (mldr_file_has_arch(path, cputype))
		return false;
	for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++)
	{
		if (used < why_size && mldr_file_has_arch(path, known[i]))
			used += snprintf(why + used, why_size - used, "%s%s", used ? " " : "", mldr_arch_name(known[i]));
	}
	return used != 0;
}

const char* mldr_x86_64_no_address_space(uintptr_t commpage)
{
	return host_has_address(commpage) ? NULL : "it needs a 47-bit address space, and this system's kernel offers less";
}

bool mldr_prefs_without_x86_64(const uint8_t* header, size_t length, uint64_t file_size, const uint32_t prefs[4],
		uint32_t out[4])
{
	const uint32_t x86_64 = 0x01000007u, any = 0xffffffffu;
	uint32_t kept[4] = { 0, 0, 0, 0 };
	size_t count = 0;
	bool listed = false, accepts_other = false;

	for (size_t i = 0; i < 4 && prefs[i] != 0; i++)
	{
		struct mldr_fat_slice slice;

		if (prefs[i] == x86_64)
		{
			listed = true;
			continue;
		}
		kept[count++] = prefs[i];
		accepts_other = accepts_other || prefs[i] == any ||
			mldr_fat_select(header, length, file_size, NULL, prefs[i], 0, 0, &slice) == MLDR_FAT_OK;
	}
	if (!listed || !accepts_other)
		return false;
	memcpy(out, kept, sizeof(kept));
	return true;
}
