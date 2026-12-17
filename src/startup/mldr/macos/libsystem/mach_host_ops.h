/* SPDX-License-Identifier: GPL-3.0-only */
/* Host mach_msg fallback ops table passed by launch.c via apple[] ("darling_mach_ops=0x...") for per-OS trap -47 changes. */
#ifndef MACMLDR_MACH_HOST_OPS_H
#define MACMLDR_MACH_HOST_OPS_H

#include <stdint.h>

#define DARLING_MACH_HOST_OPS_MAGIC 0x444d4f50u /* "DMOP" */
#define DARLING_MACH_HOST_OPS_VER 1u

struct darling_mach_host_ops {
	uint32_t magic;
	uint32_t version;
	int (*mach_msg_fn)(void *msg, int option, uint32_t send_size, uint32_t rcv_size, uint32_t rcv_name, uint32_t timeout, uint32_t notify);
	int (*mach_msg_overwrite_fn)(void *msg, int option, uint32_t send_size, uint32_t rcv_size, uint32_t rcv_name, uint32_t timeout, uint32_t notify, void *rcv_msg, uint32_t rcv_limit);
	int (*task_get_special_port_fn)(uint32_t task, int which, uint32_t *port);
	int (*task_set_special_port_fn)(uint32_t task, int which, uint32_t port);
};

#endif
