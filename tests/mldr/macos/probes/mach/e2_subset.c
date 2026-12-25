/* SPDX-License-Identifier: GPL-3.0-only */
/* the public bootstrap_subset API, called through host libSystem. Prints its kern_return_t. */
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>

int main(void)
{
	mach_port_t sub = MACH_PORT_NULL;
	printf("bootstrap_subset_kr=%d\n", bootstrap_subset(bootstrap_port, mach_task_self(), &sub));
	return 0;
}
