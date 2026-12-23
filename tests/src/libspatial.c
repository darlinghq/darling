// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
//
// A program linked against /usr/lib/libSpatial.dylib starts, and the image it loads is the file
// installed on disk: its Mach-O header and load commands match the file byte for byte (a copy
// mapped from the dyld shared cache has different segment addresses, so it would not).
//
// Darling-specific: on macOS 11 and later the library lives only in the dyld shared cache, so the
// on-disk checks fail there by design.
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char kPath[] = "/usr/lib/libSpatial.dylib";

int main(void)
{
	const struct mach_header_64 *loaded = NULL;

	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *name = _dyld_get_image_name(i);
		if (name && strcmp(name, kPath) == 0)
			loaded = (const struct mach_header_64 *)_dyld_get_image_header(i);
	}
	if (!loaded) {
		printf("FAIL: %s is not among the loaded images\n", kPath);
		return 1;
	}

	// The installed file may be universal (make_fat): compare against the slice dyld mapped.
	struct stat st;
	int fd = open(kPath, O_RDONLY);
	unsigned char *file = NULL;
	if (fd < 0 || fstat(fd, &st) != 0 || !(file = malloc(st.st_size)) ||
	    pread(fd, file, st.st_size, 0) != (ssize_t)st.st_size) {
		printf("FAIL: cannot read %s from disk\n", kPath);
		return 1;
	}
	close(fd);

	size_t size = (size_t)st.st_size, off = 0, want = sizeof *loaded + loaded->sizeofcmds;
	if (size >= sizeof(struct fat_header) && *(uint32_t *)file == FAT_CIGAM) {
		uint32_t count = OSSwapBigToHostInt32(((const struct fat_header *)file)->nfat_arch);
		const struct fat_arch *arch = (const struct fat_arch *)(file + sizeof(struct fat_header));
		int found = 0;
		for (uint32_t i = 0; i < count && sizeof(struct fat_header) + (i + 1) * sizeof *arch <= size; i++) {
			if ((cpu_type_t)OSSwapBigToHostInt32(arch[i].cputype) == loaded->cputype &&
			    ((cpu_subtype_t)OSSwapBigToHostInt32(arch[i].cpusubtype) & ~CPU_SUBTYPE_MASK) ==
			    (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
				off = OSSwapBigToHostInt32(arch[i].offset);
				found = 1;
				break;
			}
		}
		if (!found) {
			printf("FAIL: %s has no slice for the loaded architecture\n", kPath);
			return 1;
		}
	}
	if (off > size || size - off < want || memcmp(file + off, loaded, want) != 0) {
		printf("FAIL: the loaded %s is not the file on disk\n", kPath);
		return 1;
	}
	puts("PASS");
	return 0;
}
