// SPDX-License-Identifier: GPL-3.0-only
// Test-only: machsrv with one private service, darling.test.echo, that answers each simple message with its own bytes (id + 1).
// Usage: echo_service CLIENT [ARGS...]: runs CLIENT with the machsrv port as its bootstrap port and serves until it exits.
#include "../machsrv.h"
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

static void echo(struct machsrv *s, mach_msg_header_t *m)
{
	(void)s;
	mach_port_t rp = m->msgh_remote_port;
	if (!rp) return;
	if ((m->msgh_bits & MACH_MSGH_BITS_COMPLEX) || m->msgh_size > 512) { mach_port_deallocate(mach_task_self(), rp); return; }
	char buf[512];
	memcpy(buf, m, m->msgh_size);
	mach_msg_header_t *r = (void *)buf;
	r->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	r->msgh_remote_port = rp; r->msgh_local_port = MACH_PORT_NULL; r->msgh_id = m->msgh_id + 1;
	if (mach_msg(r, MACH_SEND_MSG | MACH_SEND_TIMEOUT, r->msgh_size, 0, 0, 0, 0)) mach_msg_destroy(r);
}

int main(int argc, char **argv)
{
	struct machsrv s;
	mach_port_t q;
	pid_t pid;
	int status = 0;
	if (argc < 2 || machsrv_init(&s)) return 2;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q) || mach_port_insert_right(mach_task_self(), q, q, MACH_MSG_TYPE_MAKE_SEND)) return 2;
	if (getenv("ECHO_ALLOWLIST") && machsrv_allow_load(&s, getenv("ECHO_ALLOWLIST"))) return 2;
	if (machsrv_add(&s, "darling.test.echo", q) || machsrv_watch(&s, q)) return 2;
	s.on_queue = echo; s.log = stderr;
	if (machsrv_spawn(&s, argv + 1, &pid)) return 3;
	if (machsrv_serve(&s, pid, &status)) return 4;
	fprintf(stderr, "child_exit=%d\n", WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	return 0;
}
