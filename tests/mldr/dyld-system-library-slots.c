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

// System libraries are at the same address in every process, whatever a program loaded before them (on macOS they
// come from the shared region; Darling's arm64 dyld gives each a slot by install name). The test starts itself twice:
// one child loads CoreFoundation and then libobjc, the other loads Foundation (which brings both) first. Each child
// prints the load addresses of a few system libraries; the parent compares them.
// Exits 0 and prints PASS; 1: an address differs; 2: a child failed or a library was not found.

#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

static const char* const libraries[] = {
	"/usr/lib/libobjc.A.dylib",
	"/usr/lib/system/libsystem_kernel.dylib",
	"/usr/lib/system/libsystem_c.dylib",
	"/usr/lib/system/libsystem_pthread.dylib",
	"/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation",
};
#define LIBRARY_COUNT (sizeof(libraries) / sizeof(libraries[0]))

static uintptr_t address_of(const char* path)
{
	for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
		const char* name = _dyld_get_image_name(i);
		if (name && strcmp(name, path) == 0)
			return (uintptr_t)_dyld_get_image_header(i);
	}
	return 0;
}

static int child(const char* order)
{
	if (strcmp(order, "a") == 0) {
		if (!dlopen(libraries[4], RTLD_NOW) || !dlopen(libraries[0], RTLD_NOW))
			return 2;
	} else if (!dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", RTLD_NOW)) {
		return 2;
	}
	for (size_t i = 0; i < LIBRARY_COUNT; ++i)
		printf("%lx\n", (unsigned long)address_of(libraries[i]));
	return 0;
}

static int run(const char* self, const char* order, uintptr_t addresses[LIBRARY_COUNT])
{
	int fds[2];
	if (pipe(fds) != 0)
		return 2;
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
	posix_spawn_file_actions_addclose(&actions, fds[0]);
	char* argv[] = { (char*)self, (char*)order, NULL };
	pid_t pid;
	int rc = posix_spawn(&pid, self, &actions, NULL, argv, environ);
	posix_spawn_file_actions_destroy(&actions);
	close(fds[1]);
	if (rc != 0) {
		close(fds[0]);
		return 2;
	}
	FILE* in = fdopen(fds[0], "r");
	size_t n = 0;
	unsigned long value;
	while (n < LIBRARY_COUNT && in && fscanf(in, "%lx", &value) == 1)
		addresses[n++] = value;
	if (in)
		fclose(in);
	int status = 0;
	if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0 || n != LIBRARY_COUNT)
		return 2;
	return 0;
}

int main(int argc, char** argv)
{
	if (argc == 2)
		return child(argv[1]);

	uintptr_t a[LIBRARY_COUNT], b[LIBRARY_COUNT];
	if (run(argv[0], "a", a) != 0 || run(argv[0], "b", b) != 0) {
		printf("FAIL: a child did not report\n");
		return 2;
	}
	int result = 0;
	for (size_t i = 0; i < LIBRARY_COUNT; ++i) {
		printf("%s: %#lx %#lx\n", libraries[i], (unsigned long)a[i], (unsigned long)b[i]);
		if (!a[i] || !b[i]) {
			result = 2;
		} else if (a[i] != b[i]) {
			result = result ? result : 1;
		}
	}
	printf("%s\n", result == 0 ? "PASS" : "FAIL");
	return result;
}
