// SPDX-License-Identifier: GPL-3.0-only
// Test-only: machsrv for the job-call tests (MIG ids 402 to 404). Usage: job_service [--decoy] LOG CLIENT [ARGS...]
// Runs CLIENT with the machsrv port as its bootstrap port, logs every request to LOG and serves until it exits. The client tells
// this server from a launchd by a sentinel name that carries a nonce (MACHSRV_JOB_NONCE in its environment). The server declares
// the sentinel, except with --decoy, which is a machsrv that a client must refuse.
#include "../machsrv.h"
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

int main(int argc, char **argv)
{
	struct machsrv s;
	pid_t pid;
	int status = 0, i = 1, decoy = 0;
	char nonce[32], name[MACHSRV_NAME_LEN];
	if (i < argc && !strcmp(argv[i], "--decoy")) decoy = ++i;
	if (argc < i + 2 || machsrv_init(&s)) return 2;
	if (!(s.log = fopen(argv[i], "w"))) return 2;
	setvbuf(s.log, 0, _IOLBF, 0);
	snprintf(nonce, sizeof nonce, "%08x%08x", arc4random(), arc4random());
	setenv("MACHSRV_JOB_NONCE", nonce, 1);
	snprintf(name, sizeof name, "machsrv.test.%s", nonce);
	if (!decoy && !machsrv_declare(&s, name)) return 2;
	if (machsrv_spawn(&s, argv + i + 1, &pid)) return 3;
	if (machsrv_serve(&s, pid, &status)) return 4;
	fprintf(s.log, "child_exit=%d\n", WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	return 0;
}
