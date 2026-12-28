/* SPDX-License-Identifier: GPL-3.0-only */
/* Host libSystem look-ups with the bootstrap port and the port passed to the call chosen apart, for e5_sender. The port passed
 * goes out as the request's domain port; the request itself goes to the task's bootstrap port (e5_sender logs what reaches it).
 * In both modes the port to name is handed over as a registered port.
 * "named": bootstrap port as inherited from launchd, names the sender's port.
 * "given": bootstrap port is the sender's, names launchd's port.
 * One line per name: "NAME kr=N". */
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>

int main(int argc, char **argv)
{
	mach_port_array_t ports = NULL;
	mach_msg_type_number_t n = 0;
	if (argc < 2) return 2;
	if (mach_ports_lookup(mach_task_self(), &ports, &n) || !n || !ports[0]) return 3;
	for (int i = 2; i < argc; i++) {
		mach_port_t p = MACH_PORT_NULL;
		printf("%s kr=%d\n", argv[i], bootstrap_look_up(ports[0], argv[i], &p));
	}
	return 0;
}
