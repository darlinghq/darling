// SPDX-License-Identifier: GPL-3.0-only
// machsrv --run [--allowlist FILE] CMD [ARGS...]: runs CMD (the launcher) as the child whose bootstrap port is ours, serves its
// lookups until it exits, and exits with its status (128 + signal if it was killed). A SIGTERM or SIGINT is forwarded to the child.
#include "machsrv.h"
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile pid_t child;
static void forward(int sig) { if (child > 0) kill(child, sig); }

int main(int argc, char **argv)
{
	const char *allow = 0;
	int i = 1;
	if (i < argc && !strcmp(argv[i], "--allowlist") && i + 1 < argc) { allow = argv[i + 1]; i += 2; }
	if (i >= argc || strcmp(argv[i], "--run") || i + 1 >= argc) {
		fprintf(stderr, "usage: machsrv [--allowlist FILE] --run CMD [ARGS...]\n");
		return 2;
	}
	struct machsrv s;
	pid_t pid;
	int status = 0;
	if (machsrv_init(&s)) { fprintf(stderr, "machsrv: cannot create the service port\n"); return 2; }
	if (allow && machsrv_allow_load(&s, allow)) { fprintf(stderr, "machsrv: cannot read the allowlist %s\n", allow); return 2; }
	if (getenv("MACHSRV_LOG")) s.log = stderr;
	signal(SIGTERM, forward); signal(SIGINT, forward);
	if (machsrv_spawn(&s, argv + i + 1, &pid)) { fprintf(stderr, "machsrv: cannot start %s\n", argv[i + 1]); return 3; }
	child = pid;
	if (machsrv_serve(&s, pid, &status)) { fprintf(stderr, "machsrv: wait failed\n"); return 4; }
	return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}
