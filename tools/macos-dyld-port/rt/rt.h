/* SPDX-License-Identifier: APSL-2.0 */
/* Freestanding runtime for the guest dyld: raw svc wrappers over the launcher's sys_arm64.h. No libSystem. */
#ifndef DYLD_RT_H
#define DYLD_RT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "../../../src/startup/mldr-macos/sys_arm64.h"

extern int rt_errno;

/* A raw syscall result: -errno becomes errno and -1, as libc reports it. */
static inline long rt_ret(long r)
{
	if (r < 0 && r > -4096) { rt_errno = (int)-r; return -1; }
	return r;
}

/* A Mach trap, x16 = -n, up to 8 arguments, kern_return_t in x0. */
static inline long rt_trap(long n, long a, long b, long c, long d, long e, long f, long g, long h)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c, x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e, x5 __asm__("x5") = f, x6 __asm__("x6") = g, x7 __asm__("x7") = h, x16 __asm__("x16") = -n;
	__asm__ volatile("svc #0x80" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x6), "r"(x7), "r"(x16) : "memory", "cc");
	return x0;
}

#endif
