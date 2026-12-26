/* SPDX-License-Identifier: GPL-3.0-only */
/* Finds the MIG id of mach_port_kobject: forked, alarm-bounded children send ids 3200 to 3260 to their own task port with a
 * queue, task, thread and host name each (ports are not inherited). Usage: e3_kobject_id [FIRST LAST]. */
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "mach_raw.h"

static void ask(const char *what, u32 name, i32 id)
{
	mig_t r = { { 0 }, { 0 } };
	i32 arg = (i32)name;
	long kr = mig(task_self(), id, &arg, 4, &r, MSG2_KOBJ);
	printf("id=%d name=%s kr=%lx reply_id=%d bits=%x size=%u rc=%d type=%x\n", id, what, kr, r.h.id, r.h.bits, r.h.size, mig_rc(&r), r.body[3]);
	fflush(stdout);
}

int main(int argc, char **argv)
{
	mach_port_t q;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q);
	mach_port_t names[4] = { q, mach_task_self(), mach_thread_self(), mach_host_self() };
	const char *what[4] = { "queue", "task", "thread", "host" };
	for (int i = 0; i < 4; i++) {
		natural_t type = ~0u; mach_vm_address_t addr = 0;
		kern_return_t kr = mach_port_kobject(mach_task_self(), names[i], &type, &addr);
		printf("public %s kr=%d type=%u\n", what[i], kr, type);
	}
	int first = argc > 2 ? atoi(argv[1]) : 3200, last = argc > 2 ? atoi(argv[2]) : 3260;
	for (int id = first; id <= last; id++) {
		fflush(stdout);
		pid_t p = fork();
		if (p == 0) { alarm(5); mach_port_t c; mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &c);
			const char *w[4] = { "queue", "task", "thread", "host" }; mach_port_t n[4] = { c, mach_task_self(), mach_thread_self(), mach_host_self() };
			for (int i = 0; i < 4; i++) ask(w[i], n[i], id);
			_exit(0); }
		int st = 0; waitpid(p, &st, 0);
		if (!WIFEXITED(st) || WEXITSTATUS(st)) printf("id=%d child ended: %s %d\n", id, WIFSIGNALED(st) ? "signal" : "exit", WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
	}
	return 0;
}
