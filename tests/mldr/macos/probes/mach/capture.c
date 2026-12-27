/* SPDX-License-Identifier: GPL-3.0-only */
/* capture: serve a port as CHILD's bootstrap port and hex-dump the first message it sends (how the
 * lookup layout was observed). Usage: capture CHILD [ARGS...]. No debugger, no disassembly. */
#include <mach/mach.h>
#include <spawn.h>
#include <stdio.h>
extern char **environ;

int main(int argc, char **argv)
{
	mach_port_t P;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &P);
	mach_port_insert_right(mach_task_self(), P, P, MACH_MSG_TYPE_MAKE_SEND);
	posix_spawnattr_t at; posix_spawnattr_init(&at);
	posix_spawnattr_setspecialport_np(&at, P, TASK_BOOTSTRAP_PORT);
	pid_t pid;
	if (argc < 2 || posix_spawn(&pid, argv[1], NULL, &at, argv + 1, environ)) return 2;
	char buf[4096]; mach_msg_header_t *h = (void *)buf;
	if (mach_msg(h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof buf, P, 5000, 0)) return 3;
	printf("bits=%x size=%u id=%d\n", h->msgh_bits, h->msgh_size, h->msgh_id);
	for (unsigned i = 0; i < h->msgh_size; i++) printf("%02x%s", (unsigned char)buf[i], i % 16 == 15 ? "\n" : " ");
	printf("\n");
	return 0;
}
