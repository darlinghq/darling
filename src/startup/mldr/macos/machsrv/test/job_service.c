// SPDX-License-Identifier: GPL-3.0-only
// Test-only: machsrv for the job-call tests (MIG ids 402 to 404). Usage: job_service [--decoy] LOG CLIENT [ARGS...]
// Runs CLIENT with the machsrv port as its bootstrap port, logs every request to LOG and serves until it exits. The client tells
// this server from a launchd by a sentinel name that carries a nonce (MACHSRV_JOB_NONCE in its environment). The server declares
// the sentinel, except with --decoy, which is a machsrv that a client must refuse and which passes its nonce to the client in a pipe.
#include "../machsrv.h"
#include <mach/mach.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// A message on the control port is answered with the number of names in this task's port space, as the id of the reply.
static void count(struct machsrv *s, mach_msg_header_t *m)
{
	(void)s;
	mach_port_name_array_t names;
	mach_port_type_array_t types;
	mach_msg_type_number_t n = 0, nt = 0;
	if (!m->msgh_remote_port) return;
	if (mach_port_names(mach_task_self(), &names, &n, &types, &nt)) n = 0;
	else { vm_deallocate(mach_task_self(), (vm_address_t)names, n * sizeof *names); vm_deallocate(mach_task_self(), (vm_address_t)types, nt * sizeof *types); }
	mach_msg_header_t r = { .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), .msgh_size = sizeof r, .msgh_remote_port = m->msgh_remote_port, .msgh_id = (mach_msg_id_t)n };
	if (mach_msg(&r, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof r, 0, 0, 0, 0)) mach_msg_destroy(&r);
}

// A send right that is not ours to receive on, for a name that is taken.
static mach_port_t port_for(const char *name, struct machsrv *s, int watch)
{
	mach_port_t p, t = mach_task_self();
	if (mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &p) || mach_port_insert_right(t, p, p, MACH_MSG_TYPE_MAKE_SEND)) exit(2);
	if (machsrv_add(s, name, p) || (watch && machsrv_watch(s, p))) exit(2);
	return p;
}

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
	if (decoy) { // the child inherits the read end and finds the nonce in it: the proof that this decoy started it
		int fds[2];
		char fd[16];
		if (pipe(fds) || write(fds[1], nonce, strlen(nonce)) < 0) return 2;
		close(fds[1]);
		snprintf(fd, sizeof fd, "%d", fds[0]);
		setenv("MACHSRV_JOB_DECOY_FD", fd, 1);
	}
	if (!decoy && !machsrv_declare(&s, name)) return 2;
	if (!decoy) { // "job.test.declared": to check in; "job.test.active": taken; "job.test.ctl": answers with the count of names
		if (!machsrv_declare(&s, "job.test.declared") || !machsrv_declare(&s, "job.test.declared2")) return 2;
		port_for("job.test.active", &s, 0);
		port_for("job.test.ctl", &s, 1);
		s.on_queue = count;
	}
	if (machsrv_spawn(&s, argv + i + 1, &pid)) return 3;
	if (machsrv_serve(&s, pid, &status)) return 4;
	fprintf(s.log, "child_exit=%d\n", WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	return 0;
}
