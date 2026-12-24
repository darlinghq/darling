/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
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

/*
 * In a process that has a dyld shared cache mapped, dyld_shared_cache_file_path()
 * names the cache file: an absolute path to a file that starts with the cache
 * magic "dyld_v1". The simulator's dyld finds that path through the host dyld
 * (fsgetpath() of the cache file's IDs), so the test is meant for iOS
 * simulator processes: build it for the simulator, e.g.
 *   clang -target x86_64-apple-ios17.0-simulator -isysroot <iPhoneSimulator.sdk> ...
 * and run it with "xcrun simctl spawn <device> <path>". It also passes as a
 * macOS program when a shared cache is mapped.
 *
 * Prints PASS and exits 0; prints SKIP and exits 0 if no cache is mapped.
 */
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern const void *_dyld_get_shared_cache_range(size_t *length);
extern const char *dyld_shared_cache_file_path(void);

int main(void)
{
	size_t length = 0;
	const char *path;
	char magic[8] = { 0 };
	int fd;

	if (_dyld_get_shared_cache_range(&length) == NULL || length == 0) {
		printf("SKIP: no shared cache is mapped\n");
		return 0;
	}

	path = dyld_shared_cache_file_path();
	if (path == NULL) {
		printf("FAIL: dyld_shared_cache_file_path() returned NULL with a cache mapped\n");
		return 1;
	}
	if (path[0] != '/') {
		printf("FAIL: the cache path \"%s\" is not absolute\n", path);
		return 1;
	}

	fd = open(path, O_RDONLY);
	if (fd < 0 || read(fd, magic, 7) != 7) {
		printf("FAIL: cannot read the cache file \"%s\"\n", path);
		return 1;
	}
	close(fd);
	if (strncmp(magic, "dyld_v1", 7) != 0) {
		printf("FAIL: \"%s\" does not start with the cache magic\n", path);
		return 1;
	}

	printf("PASS\n");
	return 0;
}
