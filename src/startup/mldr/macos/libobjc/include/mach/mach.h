/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's mach/mach.h plus the three Mach calls objc4 makes that no libSystem header declares yet: task_threads and
 * thread_get_state (objc-cache.mm reads other threads' program counters) and vm_remap (block trampolines). The signatures are the
 * public Mach ones. */
#ifndef LS_OBJC_MACH_MACH_H
#define LS_OBJC_MACH_MACH_H
#include_next <mach/mach.h>
#include <mach/machine/thread_status.h>
typedef mach_port_t thread_act_t;
typedef thread_act_t *thread_act_array_t;
typedef thread_act_t *thread_act_port_array_t;
typedef natural_t *thread_state_t;
typedef int thread_state_flavor_t;
#ifdef __cplusplus
extern "C" {
#endif
kern_return_t task_threads(mach_port_t task, thread_act_array_t *threads, mach_msg_type_number_t *count);
kern_return_t thread_get_state(mach_port_t thread, thread_state_flavor_t flavor, thread_state_t state, mach_msg_type_number_t *count);
kern_return_t vm_remap(mach_port_t target, vm_address_t *address, vm_size_t size, vm_address_t mask, int flags, mach_port_t src_task,
	vm_address_t src_address, boolean_t copy, vm_prot_t *cur_protection, vm_prot_t *max_protection, vm_inherit_t inheritance);
#ifdef __cplusplus
}
#endif
#endif
