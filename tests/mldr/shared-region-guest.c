/* Copyright (C) 2026 Lubos Dolezel */
// Guest test: no host mapping lies in the shared region of a 64-bit Intel process.
//
// dyld maps a shared cache (such as the one of a Simulator runtime) at the addresses it was built for, from
// 0x7ff800000000 up, over anything that is there. Linux places the vdso and the host's libraries at random
// near the top of the address space, so now and then they would be in that range and be overwritten. mldr has
// to start again until they are not. The placement is random: the program runs itself several hundred times.
//
//   clang -target x86_64-apple-macos11 shared-region-guest.c -o shared-region-guest
//   darling shell ./shared-region-guest [runs]
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define SHARED_REGION_START 0x7ff800000000UL
#define SHARED_REGION_END 0x7fffc0000000UL

extern char** environ;

// Returns the number of host mappings in the region. The host's stack, which is always near the end, may be there.
static int check_self(void)
{
	FILE* maps = fopen("/Volumes/SystemRoot/proc/self/maps", "r");
	char line[1024];
	int found = 0;

	if (maps == NULL)
		return 100;

	while (fgets(line, sizeof(line), maps) != NULL) {
		unsigned long start, end;
		char* name = strchr(line, '/');

		if (sscanf(line, "%lx-%lx", &start, &end) != 2 || end <= SHARED_REGION_START || start >= SHARED_REGION_END)
			continue;
		if (strstr(line, "[vdso]") != NULL || strstr(line, "[vvar") != NULL
			|| (name != NULL && (strstr(name, "/ld-linux") != NULL || strstr(name, "/libc.so") != NULL))) {
			printf("in the shared region: %s", line);
			++found;
		}
	}
	fclose(maps);
	return found;
}

int main(int argc, char** argv)
{
	if (argc == 2 && strcmp(argv[1], "--check") == 0)
		return check_self() != 0;

	int runs = argc > 1 ? atoi(argv[1]) : 400, bad = 0;
	char* child_argv[] = { argv[0], "--check", NULL };

	for (int i = 0; i < runs; i++) {
		pid_t pid;
		int status;

		if (posix_spawn(&pid, argv[0], NULL, NULL, child_argv, environ) != 0 || waitpid(pid, &status, 0) != pid) {
			perror("posix_spawn");
			return 2;
		}
		if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
			++bad;
	}

	printf("%s: %d of %d processes have host mappings in the shared region\n", bad ? "FAIL" : "PASS", bad, runs);
	return bad != 0;
}
