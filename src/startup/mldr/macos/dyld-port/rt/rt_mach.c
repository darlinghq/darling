/* SPDX-License-Identifier: APSL-2.0 */
/* Portions Copyright (c) Darling contributors. Licensed under the Apple Public Source License Version 2.0 (https://www.opensource.apple.com/apsl/). */
/* Mach traps dyld calls, over raw svc. Trap numbers are the public syscall_sw.h values. */
#include "rt.h"

typedef unsigned int port_t;
enum { KR_OK = 0, KR_FAIL = 5, KR_NOT_SUPPORTED = 46 };
enum { T_VM_ALLOCATE = 10, T_VM_DEALLOCATE = 12, T_VM_PROTECT = 14, T_PORT_ALLOCATE = 16, T_PORT_DEALLOCATE = 18,
	T_PORT_INSERT_RIGHT = 21, T_PORT_CONSTRUCT = 24, T_PORT_DESTRUCT = 25, T_THREAD_SELF = 27, T_TASK_SELF = 28,
	T_THREAD_SWITCH = 61, T_TIMEBASE = 89 };

port_t mach_task_self_;
unsigned long vm_page_size = 16384, vm_kernel_page_mask = 16383;

/* dyld calls this after it fixed itself up; the apple vector holds nothing macOS needs. */
void mach_init(const char **apple)
{
	(void)apple;
	mach_task_self_ = (port_t)rt_trap(T_TASK_SELF, 0, 0, 0, 0, 0, 0, 0, 0);
}
port_t task_self_trap(void) { return (port_t)rt_trap(T_TASK_SELF, 0, 0, 0, 0, 0, 0, 0, 0); }
port_t mach_thread_self(void) { return (port_t)rt_trap(T_THREAD_SELF, 0, 0, 0, 0, 0, 0, 0, 0); }
int vm_allocate(port_t t, unsigned long *a, unsigned long n, int flags) { return (int)rt_trap(T_VM_ALLOCATE, t, (long)a, (long)n, flags, 0, 0, 0, 0); }
int vm_deallocate(port_t t, unsigned long a, unsigned long n) { return (int)rt_trap(T_VM_DEALLOCATE, t, (long)a, (long)n, 0, 0, 0, 0, 0); }
int vm_protect(port_t t, unsigned long a, unsigned long n, int max, int prot) { return (int)rt_trap(T_VM_PROTECT, t, (long)a, (long)n, max, prot, 0, 0, 0); }
void *memmove(void *, const void *, unsigned long);
int vm_copy(port_t t, unsigned long src, unsigned long n, unsigned long dst) { (void)t; memmove((void *)dst, (void *)src, n); return KR_OK; }
int mach_port_allocate(port_t t, int right, port_t *name) { return (int)rt_trap(T_PORT_ALLOCATE, t, right, (long)name, 0, 0, 0, 0, 0); }
int mach_port_deallocate(port_t t, port_t name) { return (int)rt_trap(T_PORT_DEALLOCATE, t, name, 0, 0, 0, 0, 0, 0); }
int mach_port_insert_right(port_t t, port_t name, port_t poly, int ptype) { return (int)rt_trap(T_PORT_INSERT_RIGHT, t, name, poly, ptype, 0, 0, 0, 0); }
int mach_port_construct(port_t t, void *opts, unsigned long ctx, port_t *name) { return (int)rt_trap(T_PORT_CONSTRUCT, t, (long)opts, (long)ctx, (long)name, 0, 0, 0, 0); }
int mach_port_destruct(port_t t, port_t name, int srdelta, unsigned long guard) { return (int)rt_trap(T_PORT_DESTRUCT, t, name, srdelta, (long)guard, 0, 0, 0, 0); }
int thread_switch(port_t t, int opt, unsigned time) { return (int)rt_trap(T_THREAD_SWITCH, t, opt, time, 0, 0, 0, 0, 0); }
int mach_timebase_info(void *info) { return (int)rt_trap(T_TIMEBASE, (long)info, 0, 0, 0, 0, 0, 0, 0); }
unsigned long long mach_absolute_time(void)
{
	unsigned long long v;
	__asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(v));
	return v;
}

/* No message can be sent yet: a send through trap -31 is killed by a guard on macOS 26.1 (tests/mldr/macos/probes/mach/mach_raw.h),
 * and mach_msg_overwrite has a 9th argument on the stack that rt_trap cannot pass. Both fail until a caller needs them. */
int mach_msg(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify)
{
	(void)m; (void)opt; (void)ssz; (void)rsz; (void)rn; (void)to; (void)notify;
	return KR_NOT_SUPPORTED;
}
int mach_msg_overwrite(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl)
{
	(void)m; (void)opt; (void)ssz; (void)rsz; (void)rn; (void)to; (void)notify; (void)rm; (void)rl;
	return KR_NOT_SUPPORTED;
}
void mach_msg_destroy(void *m) { (void)m; }
int task_info(port_t t, int flavor, void *out, unsigned *n) { (void)t; (void)flavor; (void)out; (void)n; return KR_NOT_SUPPORTED; }
int thread_info(port_t t, int flavor, void *out, unsigned *n) { (void)t; (void)flavor; (void)out; (void)n; return KR_NOT_SUPPORTED; }
int task_dyld_process_info_notify_get(void *names, unsigned *n) { (void)names; (void)n; return KR_NOT_SUPPORTED; }
