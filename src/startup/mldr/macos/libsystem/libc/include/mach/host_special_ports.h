/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach host_special_ports.h for the private libSystem, written clean-room. */
#ifndef LS_MACH_HOST_SPECIAL_PORTS_H
#define LS_MACH_HOST_SPECIAL_PORTS_H

#define HOST_PORT               1
#define HOST_PRIV_PORT          2
#define HOST_IO_MASTER_PORT     3
#define TASK_BOOTSTRAP_PORT     4
#define HOST_LOCAL_NODE         (-1)

#define host_get_host_port(host, port) \
	(host_get_special_port((host), HOST_LOCAL_NODE, HOST_PORT, (port)))

#endif
