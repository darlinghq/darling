/* SPDX-License-Identifier: APSL-2.0 */
/* Portions Copyright (c) Darling contributors. Licensed under the Apple Public Source License Version 2.0 (https://www.opensource.apple.com/apsl/). */
/* Freestanding runtime for the guest dyld: raw svc wrappers, no libSystem, and no GPL header (this goes into the APSL binary). */
#ifndef DYLD_RT_H
#define DYLD_RT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

/* BSD syscall: number in x16, args in x0-x5, `svc #0x80`; the carry flag marks an error and x0 then holds errno, returned as -errno. */
static inline long sys_call6(long n, long a, long b, long c, long d, long e, long f)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d, x4 __asm__("x4") = e, x5 __asm__("x5") = f, x16 __asm__("x16") = n;
	unsigned long err;
	__asm__ volatile("svc #0x80\n\tcset %2, cs" : "+r"(x0), "+r"(x1), "=&r"(err) : "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x16) : "memory", "cc");
	return err ? -x0 : x0;
}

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
