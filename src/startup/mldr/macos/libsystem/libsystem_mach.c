// SPDX-License-Identifier: GPL-3.0-only
// Self ports, port lifecycle and vm_allocate for the private libSystem: thin wrappers over the Mach traps. Interface
// facts only, see PROVENANCE.md. No state, so they work without any initialiser having run.
#include "mach_msg.h"

typedef int kern_return_t;
typedef mach_u32 mach_port_t;

mach_port_t mach_task_self(void) { return (mach_port_t)MACH_T1(MACH_N_TASK_SELF, 0); }
mach_port_t mach_thread_self(void) { return (mach_port_t)MACH_T1(MACH_N_THREAD_SELF, 0); }
mach_port_t mach_host_self(void) { return (mach_port_t)MACH_T1(MACH_N_HOST_SELF, 0); }
mach_port_t mach_reply_port(void) { return (mach_port_t)MACH_T1(MACH_N_REPLY_PORT, 0); }

kern_return_t mach_port_allocate(mach_port_t task, mach_u32 right, mach_port_t *name)
{
	return (kern_return_t)MACH_T3(MACH_N_PORT_ALLOCATE, task, right, name);
}
kern_return_t mach_port_deallocate(mach_port_t task, mach_port_t name) { return (kern_return_t)MACH_T2(MACH_N_PORT_DEALLOCATE, task, name); }
kern_return_t mach_port_mod_refs(mach_port_t task, mach_port_t name, mach_u32 right, int delta)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_MOD_REFS, task, name, right, delta);
}
kern_return_t mach_port_insert_right(mach_port_t task, mach_port_t name, mach_port_t poly, mach_u32 how)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_INSERT_RIGHT, task, name, poly, how);
}
kern_return_t mach_port_construct(mach_port_t task, const void *options, mach_u64 context, mach_port_t *name)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_CONSTRUCT, task, options, context, name);
}
kern_return_t mach_port_destruct(mach_port_t task, mach_port_t name, int srdelta, mach_u64 guard)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_DESTRUCT, task, name, srdelta, guard);
}

kern_return_t vm_allocate(mach_port_t task, mach_u64 *addr, mach_u64 size, int flags) { return mach_vm_allocate_trap(task, addr, size, flags); }
kern_return_t vm_deallocate(mach_port_t task, mach_u64 addr, mach_u64 size) { return (kern_return_t)MACH_T3(MACH_N_VM_DEALLOCATE, task, addr, size); }

// Queue destinations only until the destination classifier arrives: a send to a kernel object would be killed.
kern_return_t mach_msg(void *msg, int option, mach_u32 send_size, mach_u32 rcv_size, mach_port_t rcv_name, mach_u32 timeout, mach_port_t notify)
{
	(void)notify;
	return mach_msg2_trap(msg, (mach_u64)(mach_u32)option | MACH_CLASS_QUEUE, send_size, rcv_size, rcv_name, timeout);
}
