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

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "dylinker_path.h"
#include "fat_slice.h"

#define PATH_SIZE 4096

const char* mldr_inherited_dylinker_root(const char* explicit_root, const char* inherited_root) {
	static char root[PATH_SIZE];

	if (explicit_root || !inherited_root || inherited_root[0] != '/' || strcmp(inherited_root, "/") == 0)
		return NULL;

	const size_t length = strcspn(inherited_root, ":");
	if (length >= sizeof(root))
		return NULL;
	memcpy(root, inherited_root, length);
	root[length] = '\0';
	return root;
}

// Writes root followed by the name into path; false if that does not fit.
static bool join(char path[PATH_SIZE], const char* root, const char* name, size_t name_size) {
	const size_t root_len = strlen(root);

	if (root_len + name_size > PATH_SIZE - 1)
		return false;
	memcpy(path, root, root_len);
	memcpy(path + root_len, name, name_size);
	path[root_len + name_size] = '\0';
	return true;
}

bool mldr_file_has_arch(const char* path, uint32_t cputype) {
	uint8_t header[MLDR_FAT_MAX_HEADER];
	struct mldr_fat_slice slice;
	struct stat st;
	bool found = false;
	const int fd = open(path, O_RDONLY | O_CLOEXEC);

	if (fd == -1)
		return false;
	const ssize_t length = read(fd, header, sizeof(header));
	if (length >= 8 && mldr_fat_is_magic(header)) {
		found = fstat(fd, &st) == 0 &&
		        mldr_fat_select(header, length, st.st_size, NULL, cputype, 0, 0, &slice) == MLDR_FAT_OK;
	} else if (length >= 8) {
		uint32_t thin[2];
		memcpy(thin, header, sizeof(thin));
		if (thin[0] == MH_MAGIC || thin[0] == MH_MAGIC_64)
			found = thin[1] == cputype;
		else if (thin[0] == MH_CIGAM) // load64 never swaps
			found = __builtin_bswap32(thin[1]) == cputype;
	}
	close(fd);
	return found;
}

const char* mldr_dylinker_path(const struct load_results* lr, const char* name, size_t name_size, uint32_t cputype) {
	static char path[PATH_SIZE];

	if (lr->dylinker_root && join(path, lr->dylinker_root, name, name_size) && mldr_file_has_arch(path, cputype))
		return path;
	if (!join(path, lr->root_path ? lr->root_path : "", name, name_size)) {
		fprintf(stderr, "Dynamic loader path too long\n");
		exit(1);
	}
	return path;
}
