/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * This file is part of Darling and is licensed under the terms of the GNU GPL, version 3 or later.
 */
// The default macOS volume is case insensitive, and dyld finds a library whose path is spelt in another case than the
// file system has it: through an rpath of the executable and through dlopen(), in small and in large directories.
//
// argv[1]: a library to copy into a temporary directory (a host path is accepted)

#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

#define LIB "libdyld_name_lookup_lib.dylib"
#define FILLERS 600

static char root[64];
static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

static const char* in_root(const char* name)
{
	static char path[1024];
	snprintf(path, sizeof(path), "%s/%s", root, name);
	return path;
}

static int copy_file(const char* from, const char* to)
{
	char buf[65536];
	ssize_t n;
	int in = open(from, O_RDONLY);
	if (in < 0)
		return -1;
	int out = open(to, O_WRONLY | O_CREAT | O_EXCL, 0755);
	if (out < 0) {
		close(in);
		return -1;
	}
	while ((n = read(in, buf, sizeof(buf))) > 0) {
		if (write(out, buf, n) != n) {
			n = -1;
			break;
		}
	}
	close(in);
	close(out);
	return n == 0 ? 0 : -1;
}

static int loads(const char* path)
{
	void* handle = dlopen(path, RTLD_NOW);
	if (handle == NULL)
		return 0;
	int (*value)(void) = (int (*)(void))dlsym(handle, "dyld_name_lookup_value");
	int ok = value != NULL && value() == 42;
	dlclose(handle);
	return ok;
}

static void remove_tree(const char* path)
{
	DIR* dir = opendir(path);
	if (dir != NULL) {
		struct dirent* entry;
		while ((entry = readdir(dir)) != NULL) {
			char child[1024];
			if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
				continue;
			snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
			if (unlink(child) != 0)
				remove_tree(child);
		}
		closedir(dir);
	}
	rmdir(path);
}

int main(int argc, char** argv)
{
	if (argc == 2 && strcmp(argv[1], "child") == 0)
		return loads("@rpath/" LIB) ? 0 : 1;
	if (argc != 2) {
		fprintf(stderr, "usage: %s library\n", argv[0]);
		return 2;
	}

	char lib[1024];
	snprintf(lib, sizeof(lib), "%s%s", access(argv[1], R_OK) == 0 ? "" : "/Volumes/SystemRoot", argv[1]);

	char exe[1024];
	uint32_t size = sizeof(exe);
	if (_NSGetExecutablePath(exe, &size) != 0)
		return 2;

	strcpy(root, "/tmp/dyld_name_lookup.XXXXXX");
	if (mkdtemp(root) == NULL || mkdir(in_root("MacOS"), 0755) != 0 || mkdir(in_root("PlugIns"), 0755) != 0
		|| mkdir(in_root("Large"), 0755) != 0 || copy_file(exe, in_root("MacOS/program")) != 0
		|| copy_file(lib, in_root("PlugIns/" LIB)) != 0) {
		perror("setup");
		return 2;
	}

	// the executable's rpath is @executable_path/../Plugins; the directory is PlugIns
	char program[1024];
	strcpy(program, in_root("MacOS/program"));
	char* child_argv[] = { program, "child", NULL };
	pid_t pid;
	int status = -1;
	check(posix_spawn(&pid, program, NULL, NULL, child_argv, environ) == 0 && waitpid(pid, &status, 0) == pid
		&& WIFEXITED(status) && WEXITSTATUS(status) == 0, "rpath in another spelling");

	check(loads(in_root("plugins/" LIB)), "dlopen, directory in another spelling");
	check(loads(in_root("PlugIns/LIBDYLD_NAME_LOOKUP_LIB.dylib")), "dlopen, file name in another spelling");
	check(!loads(in_root("plugins/libmissing.dylib")), "dlopen of a missing library fails");

	int i;
	for (i = 0; i < FILLERS; i++) {
		char name[64];
		snprintf(name, sizeof(name), "Large/a_filler_with_a_rather_long_name_%04d", i);
		int fd = open(in_root(name), O_WRONLY | O_CREAT, 0644);
		if (fd < 0)
			break;
		close(fd);
	}
	check(i == FILLERS, "filled the large directory");
	check(!loads(in_root("large/liblate.dylib")), "dlopen before the library exists fails");
	check(copy_file(lib, in_root("Large/LibLate.dylib")) == 0 && loads(in_root("large/liblate.dylib")),
		"dlopen in a large directory, after a failed lookup of the same name");

	remove_tree(root);
	return failures != 0;
}
