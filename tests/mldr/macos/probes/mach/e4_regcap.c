/* SPDX-License-Identifier: GPL-3.0-only */
/* e4_regcap register|check_in|look_up NAME: the public-API client whose request capture.c records.
 * Behind capture.c (our port is its bootstrap port) nothing reaches the real launchd. */
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
	mach_port_t p = MACH_PORT_NULL;
	if (argc < 3) return 2;
	if (!strcmp(argv[1], "register")) {
		mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p);
		mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND);
		printf("kr=%d\n", bootstrap_register(bootstrap_port, argv[2], p));
	} else if (!strcmp(argv[1], "check_in")) printf("kr=%d\n", bootstrap_check_in(bootstrap_port, argv[2], &p));
	else if (!strcmp(argv[1], "look_up")) printf("kr=%d\n", bootstrap_look_up(bootstrap_port, argv[2], &p));
	else return 2;
	return 0;
}
