// SPDX-License-Identifier: GPL-3.0-only
// Test-only: machsrv with one declared check_in service. Usage: seed_service NAME CLIENT [ARGS...]. SEED_ALLOWLIST names an allowlist file.
#include "../machsrv.h"
#include <stdlib.h>
#include <sys/wait.h>

int main(int argc, char **argv)
{
	struct machsrv s;
	pid_t pid;
	int status = 0;
	if (argc < 3 || machsrv_init(&s)) return 2;
	if (getenv("SEED_ALLOWLIST") && machsrv_allow_load(&s, getenv("SEED_ALLOWLIST"))) return 2;
	if (machsrv_declare(&s, argv[1]) == MACH_PORT_NULL) return 2;
	s.log = stderr;
	if (machsrv_spawn(&s, argv + 2, &pid)) return 3;
	if (machsrv_serve(&s, pid, &status)) return 4;
	fprintf(stderr, "child_exit=%d\n", WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	return 0;
}
