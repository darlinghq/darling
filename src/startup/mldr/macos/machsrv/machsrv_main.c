// SPDX-License-Identifier: GPL-3.0-only
// machsrv [--allowlist FILE] [--lock FILE] --run CMD [ARGS...]: runs CMD as the child whose bootstrap port is ours, serves it until it
// exits and returns its status (128 + signal); SIGTERM and SIGINT are forwarded. --lock: exclusive flock, exit 5 if taken, not inherited.
#include "machsrv.h"
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile pid_t child;
static void forward(int sig) { if (child > 0) kill(child, sig); }

int main(int argc, char **argv)
{
	const char *allow = 0, *lock = 0;
	int i = 1;
	for (; i + 1 < argc; i += 2) {
		if (!strcmp(argv[i], "--allowlist")) allow = argv[i + 1];
		else if (!strcmp(argv[i], "--lock")) lock = argv[i + 1];
		else break;
	}
	if (i >= argc || strcmp(argv[i], "--run") || i + 1 >= argc) {
		fprintf(stderr, "usage: machsrv [--allowlist FILE] [--lock FILE] --run CMD [ARGS...]\n");
		return 2;
	}
	if (lock) {
		int fd = open(lock, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
		if (fd < 0) { fprintf(stderr, "machsrv: cannot open the lock %s\n", lock); return 2; }
		if (flock(fd, LOCK_EX | LOCK_NB)) { fprintf(stderr, "machsrv: another helper holds %s\n", lock); return 5; }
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
