/* SPDX-License-Identifier: GPL-3.0-only */
/* public-API bootstrap_look_up through host libSystem, one line per name: "NAME kr=N". */
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>

int main(int argc, char **argv)
{
	for (int i = 1; i < argc; i++) {
		mach_port_t p = MACH_PORT_NULL;
		printf("%s kr=%d\n", argv[i], bootstrap_look_up(bootstrap_port, argv[i], &p));
	}
	return 0;
}
