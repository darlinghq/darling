// SPDX-License-Identifier: GPL-3.0-only
// Unit tests for machsrv_serve_many(): invalid arguments, count == 0, and on_reap ordering before waitpid.
#include "machsrv.h"
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t g_pids[2];
static int g_seen[2];
static int g_alive_at_reap[2];

static void record_reap(int idx)
{
	if (idx < 0 || idx >= 2) return;
	g_seen[idx]++;
	g_alive_at_reap[idx] = (kill(g_pids[idx], 0) == 0);
}

static int check(int ok, const char *what)
{
	if (!ok) { fprintf(stderr, "FAIL: %s\n", what); return 1; }
	return 0;
}

int main(void)
{
	struct machsrv s;
	if (machsrv_init(&s)) return 2;
	pid_t bad0[1] = {0}, badneg[1] = {-1}, dummy[MACHSRV_MAX_CHILDREN + 1];
	int st[MACHSRV_MAX_CHILDREN + 1] = {0};
	for (int i = 0; i <= MACHSRV_MAX_CHILDREN; i++) dummy[i] = 1;

	int fail = 0;
	fail |= check(machsrv_serve_many(0, dummy, 0, st, 0) == -1, "null s");
	fail |= check(machsrv_serve_many(&s, dummy, -1, st, 0) == -1, "count < 0");
	fail |= check(machsrv_serve_many(&s, dummy, MACHSRV_MAX_CHILDREN + 1, st, 0) == -1, "count > max");
	fail |= check(machsrv_serve_many(&s, 0, 1, st, 0) == -1, "null pids");
	fail |= check(machsrv_serve_many(&s, dummy, 1, 0, 0) == -1, "null statuses");
	fail |= check(machsrv_serve_many(&s, bad0, 1, st, 0) == -1, "pids[0] == 0");
	fail |= check(machsrv_serve_many(&s, badneg, 1, st, 0) == -1, "pids[0] == -1");
	fail |= check(machsrv_serve_many(&s, 0, 0, 0, 0) == 0, "count == 0");
	fail |= check(machsrv_serve(&s, 0, &st[0]) == -1, "serve pid == 0");
	fail |= check(machsrv_serve(&s, -1, &st[0]) == -1, "serve pid < 0");
	fail |= check(machsrv_serve(&s, 1, 0) == -1, "serve null status");
	if (fail) return 3;

	char *c0[] = { "/usr/bin/true", 0 };
	char *c1[] = { "/bin/sleep", "0.5", 0 };
	if (machsrv_spawn(&s, c0, &g_pids[0]) || machsrv_spawn(&s, c1, &g_pids[1])) {
		fprintf(stderr, "FAIL: spawn\n");
		return 4;
	}
	int statuses[2] = {-1, -1};
	fail |= check(machsrv_serve_many(&s, g_pids, 2, statuses, record_reap) == 0, "serve_many ok");
	fail |= check(g_seen[0] == 1 && g_seen[1] == 1, "on_reap called once per child");
	fail |= check(g_alive_at_reap[0] == 1 && g_alive_at_reap[1] == 1, "child unreaped during on_reap");
	fail |= check(WIFEXITED(statuses[0]) && WEXITSTATUS(statuses[0]) == 0, "child 0 exit 0");
	fail |= check(WIFEXITED(statuses[1]) && WEXITSTATUS(statuses[1]) == 0, "child 1 exit 0");
	if (fail) return 5;
	printf("mach_m4_unit OK\n");
	return 0;
}
