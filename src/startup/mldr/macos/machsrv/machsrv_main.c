// SPDX-License-Identifier: GPL-3.0-only
// machsrv [--allowlist FILE] [--lock FILE] --run CMD [ARGS...] [--also CMD [ARGS...]]...: runs CMD (and optional sibling commands)
// with our service port as bootstrap port, serves until all exit and returns CMD's status (128 + signal); SIGTERM/SIGINT forwarded.
// --lock: exclusive flock, exit 5 if taken, not inherited.
#include "machsrv.h"
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t nchildren;
static volatile sig_atomic_t caught_sig;
static volatile pid_t children[MACHSRV_MAX_CHILDREN];
static void clear_child(int idx)
{
	__atomic_store_n(&children[idx], 0, __ATOMIC_RELEASE);
}

static void forward(int sig)
{
	__atomic_store_n(&caught_sig, sig, __ATOMIC_SEQ_CST);
	sig_atomic_t n = __atomic_load_n(&nchildren, __ATOMIC_SEQ_CST);
	for (sig_atomic_t k = 0; k < n; k++) {
		pid_t child = __atomic_load_n(&children[k], __ATOMIC_ACQUIRE);
		if (child > 0) kill(child, sig);
		(void)child;
	}
}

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
		fprintf(stderr, "usage: machsrv [--allowlist FILE] [--lock FILE] --run CMD [ARGS...] [--also CMD [ARGS...]]...\n");
		return 2;
	}
	char **argbuf = calloc((size_t)argc + 1, sizeof *argbuf);
	if (!argbuf) { fprintf(stderr, "machsrv: out of memory\n"); return 2; }
	char **cmds[MACHSRV_MAX_CHILDREN];
	int ncmds = 0, out = 0, cur = i + 1;
	cmds[ncmds++] = &argbuf[out];
	for (; cur < argc; cur++) {
		if (!strcmp(argv[cur], "--also")) {
			if (&argbuf[out] == cmds[ncmds - 1] || !cmds[ncmds - 1][0] || !cmds[ncmds - 1][0][0]) {
				fprintf(stderr, "machsrv: empty command\n");
				free(argbuf);
				return 2;
			}
			if (ncmds == MACHSRV_MAX_CHILDREN) {
				fprintf(stderr, "machsrv: too many commands (max %d)\n", MACHSRV_MAX_CHILDREN);
				free(argbuf);
				return 2;
			}
			argbuf[out++] = 0;
			cmds[ncmds++] = &argbuf[out];
		} else {
			argbuf[out++] = argv[cur];
		}
	}
	argbuf[out] = 0;
	if (!cmds[ncmds - 1][0] || !cmds[ncmds - 1][0][0]) {
		fprintf(stderr, "machsrv: empty command\n");
		free(argbuf);
		return 2;
	}
	if (lock) {
		int fd = open(lock, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
		if (fd < 0) { fprintf(stderr, "machsrv: cannot open the lock %s\n", lock); free(argbuf); return 2; }
		if (flock(fd, LOCK_EX | LOCK_NB)) { fprintf(stderr, "machsrv: another helper holds %s\n", lock); free(argbuf); return 5; }
	}
	struct machsrv s;
	pid_t pids[MACHSRV_MAX_CHILDREN] = {0};
	int statuses[MACHSRV_MAX_CHILDREN] = {0};
	if (machsrv_init(&s)) { fprintf(stderr, "machsrv: cannot create the service port\n"); free(argbuf); return 2; }
	if (allow && machsrv_allow_load(&s, allow)) { fprintf(stderr, "machsrv: cannot read the allowlist %s\n", allow); free(argbuf); return 2; }
	if (getenv("MACHSRV_LOG")) s.log = stderr;
	signal(SIGTERM, forward); signal(SIGINT, forward);
	for (int k = 0; k < ncmds; k++) {
		if (machsrv_spawn(&s, cmds[k], &pids[k])) {
			fprintf(stderr, "machsrv: cannot start %s\n", cmds[k][0]);
			for (int j = 0; j < k; j++) kill(pids[j], SIGTERM);
			if (k > 0) machsrv_serve_many(&s, pids, k, statuses, clear_child);
			free(argbuf);
			return 3;
		}
		__atomic_store_n(&children[k], pids[k], __ATOMIC_RELEASE);
		__atomic_store_n(&nchildren, k + 1, __ATOMIC_SEQ_CST);
		sig_atomic_t sig = __atomic_load_n(&caught_sig, __ATOMIC_SEQ_CST);
		if (sig) {
			for (int j = 0; j <= k; j++) kill(pids[j], (int)sig);
			machsrv_serve_many(&s, pids, k + 1, statuses, clear_child);
			free(argbuf);
			return 128 + (int)sig;
		}
	}
	int rc = machsrv_serve_many(&s, pids, ncmds, statuses, clear_child);
	free(argbuf);
	if (rc) { fprintf(stderr, "machsrv: wait failed\n"); return 4; }
	return WIFEXITED(statuses[0]) ? WEXITSTATUS(statuses[0]) : 128 + WTERMSIG(statuses[0]);
}
