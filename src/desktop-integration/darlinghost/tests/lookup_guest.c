// SPDX-License-Identifier: GPL-3.0-only
// lookup_guest NAME...: asks its bootstrap port for each name and prints "NAME found" or "NAME refused". It only asks for the port: nothing is sent to it.
// The request is made by hand, as a guest's library does: the Mac's bootstrap_look_up does not believe an answer that is not launchd's, so with it
// every name would look refused. Outside dh-run (first argument --mac) that one is right, and is used.
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <string.h>
#include "dh_bootstrap_raw.h"
int main(int argc, char **argv)
{
	int mac = argc > 1 && !strcmp(argv[1], "--mac");
	for (int i = 1 + mac; i < argc; i++) {
		mach_port_t p = MACH_PORT_NULL;
		int kr = mac ? bootstrap_look_up(bootstrap_port, argv[i], &p) : dh_bs_look_up(bootstrap_port, argv[i], &p);
		printf("%s %s\n", argv[i], !kr && MACH_PORT_VALID(p) ? "found" : "refused");
		if (!kr && MACH_PORT_VALID(p)) mach_port_deallocate(mach_task_self(), p);
	}
	return 0;
}
