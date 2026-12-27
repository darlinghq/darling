/* SPDX-License-Identifier: GPL-3.0-only */
/* Host mach_msg fallback ops table passed by launch.c via apple[] ("darling_mach_ops=0x...") for per-OS trap -47 changes.
 * rt_mach.c only reads the first 24 bytes (magic, version, mach_msg_fn, mach_msg_overwrite_fn); launch.c and libSystem.B.dylib must be rebuilt together. */
#ifndef MACMLDR_MACH_HOST_OPS_H
#define MACMLDR_MACH_HOST_OPS_H

#include <stdint.h>

#define DARLING_MACH_HOST_OPS_MAGIC 0x444d4f50u /* "DMOP" */
/* bump only on an incompatible change to the prefix rt_mach.c reads; appending fields keeps the version */
#define DARLING_MACH_HOST_OPS_VER 1u

struct darling_mach_host_ops {
	uint32_t magic;
	uint32_t version;
	int (*mach_msg_fn)(void *msg, int option, uint32_t send_size, uint32_t rcv_size, uint32_t rcv_name, uint32_t timeout, uint32_t notify);
	int (*mach_msg_overwrite_fn)(void *msg, int option, uint32_t send_size, uint32_t rcv_size, uint32_t rcv_name, uint32_t timeout, uint32_t notify, void *rcv_msg, uint32_t rcv_scatter_size);
	int (*task_get_special_port_fn)(uint32_t task, int which, uint32_t *port);
	int (*task_set_special_port_fn)(uint32_t task, int which, uint32_t port);
	int (*semaphore_create_fn)(uint32_t task, uint32_t *semaphore, int policy, int value);
	int (*semaphore_destroy_fn)(uint32_t task, uint32_t semaphore);
	int (*host_get_special_port_fn)(uint32_t host, int node, int which, uint32_t *port);
	int (*host_request_notification_fn)(uint32_t host, int notify_type, uint32_t notify_port);
	int (*mach_port_request_notification_fn)(uint32_t task, uint32_t name, int msgid, uint32_t sync, uint32_t notify, uint32_t notify_poly, uint32_t *previous);
	int (*mach_make_memory_entry_64_fn)(uint32_t target_task, uint64_t *size, uint64_t offset, int permission, uint32_t *object_handle, uint32_t parent_entry);
	int (*thread_policy_fn)(uint32_t thread, int policy, const int *base, uint32_t count, int set_limit);
	int (*mach_vm_map_fn)(uint32_t target, uint64_t *address, uint64_t size, uint64_t mask, int flags, uint32_t object, uint64_t offset, int copy, int cur, int max, int inheritance);
	int (*mach_vm_remap_fn)(uint32_t target, uint64_t *target_address, uint64_t size, uint64_t mask, int flags, uint32_t src_task, uint64_t src_address, int copy, int *cur, int *max, int inheritance);
};

#endif
