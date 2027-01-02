/* SPDX-License-Identifier: APSL-2.0 */
/* Freestanding runtime for the guest dyld: raw system calls, no libSystem, and no GPL header (this goes into the APSL binary). */
#ifndef DYLD_RT_H
#define DYLD_RT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#if defined(__arm64__)
#define RT_PAGE 16384
/* BSD syscall: number in x16, args in x0-x5, `svc #0x80`; the carry flag marks an error and x0 then holds errno, returned as -errno. */
static inline long sys_call6(long n, long a, long b, long c, long d, long e, long f)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d, x4 __asm__("x4") = e, x5 __asm__("x5") = f, x16 __asm__("x16") = n;
	unsigned long err;
	__asm__ volatile("svc #0x80\n\tcset %2, cs" : "+r"(x0), "+r"(x1), "=&r"(err) : "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x16) : "memory", "cc");
	return err ? -x0 : x0;
}
#elif defined(__x86_64__)
#define RT_PAGE 4096
/* BSD syscall: class 2 and the number in rax, args in rdi, rsi, rdx, r10, r8, r9; the carry flag marks an error and rax then holds errno */
static inline long sys_call6(long n, long a, long b, long c, long d, long e, long f)
{
	register long r10 __asm__("r10") = d, r8 __asm__("r8") = e, r9 __asm__("r9") = f;
	long r = 0x2000000 | n;
	unsigned char err;
	__asm__ volatile("syscall\n\tsetc %1" : "+a"(r), "=q"(err), "+d"(c), "+r"(r10), "+r"(r8), "+r"(r9), "+D"(a), "+S"(b) :: "rcx", "r11", "memory", "cc");
	return err ? -r : r;
}
#else
#error no system calls for this architecture
#endif

extern int rt_errno;

/* A raw syscall result: -errno becomes errno and -1, as libc reports it. */
static inline long rt_ret(long r)
{
	if (r < 0 && r > -4096) { rt_errno = (int)-r; return -1; }
	return r;
}

#if defined(__arm64__)
/* A Mach trap, x16 = -n, up to 8 arguments, kern_return_t in x0. */
static inline long rt_trap(long n, long a, long b, long c, long d, long e, long f, long g, long h)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c, x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e, x5 __asm__("x5") = f, x6 __asm__("x6") = g, x7 __asm__("x7") = h, x16 __asm__("x16") = -n;
	__asm__ volatile("svc #0x80" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x6), "r"(x7), "r"(x16) : "memory", "cc");
	return x0;
}
#else
/* A Mach trap: class 1 and the number in rax, six arguments as above, the last two where a called function finds them, at 8 and 16 from the
 * stack pointer. The stack moves below the red zone first. */
static inline long rt_trap(long n, long a, long b, long c, long d, long e, long f, long g, long h)
{
	register long r10 __asm__("r10") = d, r8 __asm__("r8") = e, r9 __asm__("r9") = f;
	long r = 0x1000000 | n;
	__asm__ volatile("leaq -152(%%rsp), %%rsp\n\tmovq %[g], 8(%%rsp)\n\tmovq %[h], 16(%%rsp)\n\tsyscall\n\tleaq 152(%%rsp), %%rsp"
		: "+a"(r), "+d"(c), "+r"(r10), "+r"(r8), "+r"(r9), "+D"(a), "+S"(b) : [g] "r"(g), [h] "r"(h) : "rcx", "r11", "memory", "cc");
	return r;
}
#endif

#endif
