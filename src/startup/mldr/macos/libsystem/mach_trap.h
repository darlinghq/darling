// SPDX-License-Identifier: GPL-3.0-only
// Mach traps of the private libSystem (arm64 macOS): our own register-convention wrapper and constants, each
// re-confirmed by observation (PROVENANCE.md, "Mach layer"). tests/mldr/macos/probes/mach/mach_raw.h is the research twin.
#ifndef MACH_TRAP_H
#define MACH_TRAP_H
typedef unsigned int mach_u32;
typedef unsigned long mach_u64;

// svc #0x80 with the trap number negated in x16; the result comes back in x0
static inline long mach_trap(long n, long a, long b, long c, long d, long e, long f, long g, long h)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c, x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e, x5 __asm__("x5") = f, x6 __asm__("x6") = g, x7 __asm__("x7") = h, x16 __asm__("x16") = n;
	__asm__ volatile("svc #0x80" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x6), "r"(x7), "r"(x16) : "memory", "cc");
	return x0;
}
#define MACH_T1(n, a) mach_trap(n, (long)(a), 0, 0, 0, 0, 0, 0, 0)
#define MACH_T2(n, a, b) mach_trap(n, (long)(a), (long)(b), 0, 0, 0, 0, 0, 0)
#define MACH_T3(n, a, b, c) mach_trap(n, (long)(a), (long)(b), (long)(c), 0, 0, 0, 0, 0)
#define MACH_T4(n, a, b, c, d) mach_trap(n, (long)(a), (long)(b), (long)(c), (long)(d), 0, 0, 0, 0)

enum {
	MACH_N_ABSOLUTE_TIME = -3,
	MACH_N_VM_ALLOCATE = -10, MACH_N_VM_DEALLOCATE = -12, MACH_N_PORT_ALLOCATE = -16, MACH_N_PORT_DEALLOCATE = -18,
	MACH_N_PORT_MOD_REFS = -19, MACH_N_PORT_INSERT_RIGHT = -21, MACH_N_PORT_CONSTRUCT = -24, MACH_N_PORT_DESTRUCT = -25,
	MACH_N_REPLY_PORT = -26, MACH_N_THREAD_SELF = -27, MACH_N_TASK_SELF = -28, MACH_N_HOST_SELF = -29,
	MACH_N_SEMAPHORE_SIGNAL = -33, MACH_N_SEMAPHORE_WAIT = -36, MACH_N_SEMAPHORE_TIMEDWAIT = -38,
	MACH_N_THREAD_GET_SPECIAL_REPLY_PORT = -50, MACH_N_THREAD_SWITCH = -61, MACH_N_TIMEBASE_INFO = -89
};

static inline int mach_vm_allocate_trap(mach_u32 task, mach_u64 *addr, mach_u64 size, int flags)
{
	return (int)MACH_T4(MACH_N_VM_ALLOCATE, task, addr, size, flags);
}
#endif
