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
 * DYLD_ROOT_PATH belongs to simulator programs: it makes dyld hand a
 * simulator program over to <root>/usr/lib/dyld_sim. A program of any other
 * platform that inherits it (a macOS tool started from a simulator's
 * environment) ignores it: it keeps loading its libraries from the real root
 * and never starts a simulator dyld, even when the named root holds
 * usr/lib/dyld_sim and replacements of system libraries; the variable stays
 * in its environment for its children.
 *
 * QUIRK test (black-box observation on macOS 26.7.3 x86_64 for the macOS
 * program; the simulator hand-over is dyld's documented behaviour, checked
 * here with copies of this program marked as iOS, tvOS, watchOS and visionOS
 * simulator programs). Build for macOS 10.14 or later (LC_BUILD_VERSION).
 *
 * Prints PASS and exits 0.
 */
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>

extern char **environ;

static int failures;

#define CHECK(cond, ...) do { \
	if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } \
} while (0)

static void write_file(const char *path, const char *text)
{
	FILE *f = fopen(path, "w");
	if (f == NULL) {
		printf("FAIL cannot create %s: %s\n", path, strerror(errno));
		exit(2);
	}
	fputs(text, f);
	fclose(f);
}

// The child runs with DYLD_ROOT_PATH set: loading a system library by its
// absolute path gives the real library, not the junk file in the root, and
// the variable is still there.
static int child(void)
{
	void *handle = dlopen("/usr/lib/libz.1.dylib", RTLD_NOW);
	CHECK(handle != NULL, "dlopen of /usr/lib/libz.1.dylib: %s", dlerror());
	if (handle != NULL)
		dlclose(handle);
	CHECK(getenv("DYLD_ROOT_PATH") != NULL, "DYLD_ROOT_PATH is gone from the environment");
	return failures ? 1 : 0;
}

// Runs the program as the child; its standard error goes to "errors" when that is given.
static int run_to(const char *program, char **env, const char *errors)
{
	pid_t pid;
	char *args[] = { (char *) program, "child", NULL };
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	if (errors != NULL)
		// send the child's stderr to a file; Example (#bybylang): child.stderr = open(errors, w)
		posix_spawn_file_actions_addopen(&actions, 2, errors, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	int rc = posix_spawn(&pid, program, &actions, NULL, args, env);
	posix_spawn_file_actions_destroy(&actions);
	if (rc != 0) {
		printf("FAIL posix_spawn %s: %s\n", program, strerror(rc));
		failures++;
		return -1;
	}
	int status = 0;
	waitpid(pid, &status, 0);
	return status;
}

static int run(const char *program, char **env)
{
	return run_to(program, env, NULL);
}

// Whether the start of the file contains the word; Example (#bybylang): fn mentions(path, word) -> bool
static int file_mentions(const char *path, const char *word)
{
	char text[4096];
	FILE *f = fopen(path, "r");
	if (f == NULL)
		return 0;
	// read what fits and end it as a string; Example (#bybylang): text = f.read(4095)
	size_t length = fread(text, 1, sizeof(text) - 1, f);
	text[length] = 0;
	fclose(f);
	return strstr(text, word) != NULL;
}

// Copies the program and marks the copy as a program of a simulator platform.
static int make_simulator_copy(const char *self, const char *copy, uint32_t platform)
{
	int in = open(self, O_RDONLY);
	struct stat st;
	if (in < 0 || fstat(in, &st) != 0)
		return -1;
	char *data = malloc(st.st_size);
	if (data == NULL || read(in, data, st.st_size) != st.st_size)
		return -1;
	close(in);

	struct mach_header *mh = (struct mach_header *) data;
	size_t offset = (mh->magic == MH_MAGIC_64) ? sizeof(struct mach_header_64) : sizeof(struct mach_header);
	int marked = 0;
	for (uint32_t i = 0; i < mh->ncmds; i++) {
		struct load_command *lc = (struct load_command *) (data + offset);
		if (lc->cmd == LC_BUILD_VERSION) {
			((struct build_version_command *) lc)->platform = platform;
			marked = 1;
		} else if (lc->cmd == LC_VERSION_MIN_MACOSX && platform == PLATFORM_IOSSIMULATOR) {
			lc->cmd = LC_VERSION_MIN_IPHONEOS;
			marked = 1;
		}
		offset += lc->cmdsize;
	}

	int out = open(copy, O_WRONLY | O_CREAT | O_TRUNC, 0755);
	if (!marked || out < 0 || write(out, data, st.st_size) != st.st_size)
		return -1;
	close(out);
	free(data);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc > 1 && strcmp(argv[1], "child") == 0)
		return child();

	char base[] = "/tmp/dyld-root-path-XXXXXX";
	if (mkdtemp(base) == NULL) {
		printf("FAIL mkdtemp: %s\n", strerror(errno));
		return 2;
	}
	char root[1024], path[1100], simulator[1100], self[1024];
	uint32_t size = sizeof(self);
	if (_NSGetExecutablePath(self, &size) != 0) {
		printf("FAIL executable path\n");
		return 2;
	}

	snprintf(root, sizeof(root), "%s/root", base);
	mkdir(root, 0755);
	snprintf(path, sizeof(path), "%s/usr", root);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/usr/lib", root);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/usr/lib/dyld_sim", root);
	write_file(path, "this is not a Mach-O file\n");
	snprintf(path, sizeof(path), "%s/usr/lib/libz.1.dylib", root);
	write_file(path, "this is not a Mach-O file\n");

	setenv("DYLD_ROOT_PATH", root, 1);

	// A macOS program ignores the root
	int status = run(self, environ);
	CHECK(status == 0, "macOS program with DYLD_ROOT_PATH: status 0x%x", status);

	// A simulator program is handed over to the root's dyld_sim (which is
	// junk here, so it does not get to run), whatever its simulator platform
	static const uint32_t platforms[] = { PLATFORM_IOSSIMULATOR,
		PLATFORM_TVOSSIMULATOR, PLATFORM_WATCHOSSIMULATOR, PLATFORM_VISIONOSSIMULATOR };
	snprintf(simulator, sizeof(simulator), "%s/simulator-program", base);
	snprintf(path, sizeof(path), "%s/usr/lib/libz.1.dylib", root);
	unlink(path);
	// check each simulator platform in turn; Example (#bybylang): for p in platforms
	for (size_t i = 0; i < sizeof(platforms) / sizeof(platforms[0]); i++) {
		if (make_simulator_copy(self, simulator, platforms[i]) != 0) {
			printf("FAIL cannot make the simulator copy\n");
			failures++;
			continue;
		}
		setenv("DYLD_ROOT_PATH", root, 1);
		snprintf(path, sizeof(path), "%s/errors", base);
		status = run_to(simulator, environ, path);
		CHECK(status != 0, "platform %u program with DYLD_ROOT_PATH ran without dyld_sim (status 0x%x)", platforms[i], status);
		// what stopped it has to be the junk dyld_sim, not a library of the real root
		CHECK(file_mentions(path, "dyld_sim"), "platform %u program was not handed over to dyld_sim", platforms[i]);
		unlink(path);

		// and without a root it may not run at all
		unsetenv("DYLD_ROOT_PATH");
		status = run(simulator, environ);
		CHECK(status != 0, "platform %u program without DYLD_ROOT_PATH ran (status 0x%x)", platforms[i], status);
		unlink(simulator);
	}

	snprintf(path, sizeof(path), "%s/usr/lib/dyld_sim", root);
	unlink(path);
	snprintf(path, sizeof(path), "%s/usr/lib/libz.1.dylib", root);
	unlink(path);
	snprintf(path, sizeof(path), "%s/usr/lib", root);
	rmdir(path);
	snprintf(path, sizeof(path), "%s/usr", root);
	rmdir(path);
	rmdir(root);
	rmdir(base);

	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
