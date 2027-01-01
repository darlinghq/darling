// Copyright (C) 2026 Lubos Dolezel
//
// An inherited root must never stop a program that would start without it, so
// mldr uses its dynamic linker only when that file can run the program.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "dylinker_path.h"

#define PREFIX "/home/user/.darling"
#define LIMIT 4095
#define OURS CPU_TYPE_X86_64
#define THEIRS CPU_TYPE_ARM64

static int failures;
static char dir[] = "dylinker_path.XXXXXX";
static uint32_t wanted = OURS;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// Whether mldr takes /dyld from under `root` rather than from under the prefix.
static int uses(const char* root)
{
	const struct load_results lr = { .dylinker_root = root, .root_path = PREFIX };
	// like a load command, the name is followed by NUL padding
	static const char name[8] = "/dyld";
	const char* path = mldr_dylinker_path(&lr, name, sizeof(name), wanted);

	if (strcmp(path, PREFIX "/dyld") == 0)
		return 0;
	return strncmp(path, root, strlen(root)) == 0 && strcmp(path + strlen(root), "/dyld") == 0;
}

// Whether it does when <dir>/dyld holds these words.
static int uses_file(const uint32_t* words, size_t count)
{
	char path[64];
	snprintf(path, sizeof(path), "%s/dyld", dir);
	FILE* f = fopen(path, "wb");
	if (!f || fwrite(words, 4, count, f) != count || fclose(f) != 0)
		exit(2);
	const int used = uses(dir);
	unlink(path);
	return used;
}

// "/" followed by `length - 1` characters 'a'
static char* root_of_length(size_t length)
{
	char* root = calloc(length + 1, 1);
	memset(root, 'a', length);
	root[0] = '/';
	return root;
}

int main(void)
{
	check(strcmp(mldr_inherited_dylinker_root(NULL, "/opt/root:/second"), "/opt/root") == 0,
		"of a list of inherited roots the first is used");
	check(!mldr_inherited_dylinker_root(NULL, NULL) && !mldr_inherited_dylinker_root(NULL, "")
		&& !mldr_inherited_dylinker_root(NULL, "/") && !mldr_inherited_dylinker_root(NULL, "opt/root"),
		"a missing, empty, \"/\" or relative inherited root is ignored");
	check(!mldr_inherited_dylinker_root("/explicit", "/opt/root"), "an explicit root wins over an inherited one");
	char* root = root_of_length(LIMIT + 1);
	check(!mldr_inherited_dylinker_root(NULL, root), "an inherited root of 4096 characters is ignored");
	free(root);

	if (!mkdtemp(dir))
		return 2;
	check(!uses(dir), "a root without the file is not used");
	const uint32_t thin[] = { MH_MAGIC_64, OURS }, other[] = { MH_MAGIC_64, THEIRS };
	const uint32_t swapped[] = { MH_CIGAM, __builtin_bswap32(CPU_TYPE_POWERPC) };
	const uint32_t swapped64[] = { MH_CIGAM_64, __builtin_bswap32(OURS) };
	check(uses_file(thin, 2), "a thin file of the architecture is used");
	check(!uses_file(swapped64, 2), "a byte-swapped 64-bit file is not: the loader cannot read it");
	wanted = CPU_TYPE_POWERPC;
	check(uses_file(swapped, 2), "a byte-swapped 32-bit file of the architecture is used");
	wanted = OURS;
	check(!uses_file(other, 2), "a thin file of another architecture is not");
	// a universal header with one slice: cputype, subtype, offset, size, alignment
	uint32_t fat[] = { __builtin_bswap32(0xcafebabe), __builtin_bswap32(1), __builtin_bswap32(OURS), 0, __builtin_bswap32(28),
		__builtin_bswap32(4), 0, 0 };
	check(uses_file(fat, 8), "a universal file with the architecture is used");
	fat[2] = __builtin_bswap32(THEIRS);
	check(!uses_file(fat, 8), "a universal file without it is not");
	rmdir(dir);

	// the name takes 8 bytes, padding included
	root = root_of_length(LIMIT - 7);
	check(!uses(root), "a path under the inherited root that does not fit falls back");
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{
		const struct load_results lr = { .root_path = root };
		mldr_dylinker_path(&lr, "/dyld\0\0", 8, OURS);
		_exit(0);
	}
	int status;
	check(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 1,
		"a path under the prefix root that does not fit is rejected");
	free(root);

	return failures ? 1 : 0;
}
