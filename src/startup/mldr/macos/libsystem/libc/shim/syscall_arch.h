/* SPDX-License-Identifier: GPL-3.0-only */
/* musl's syscall layer for arm64 Darwin: BSD syscalls in x16 through svc #0x80. The kernel flags failure with the carry
 * flag and returns errno in x0, so a failure becomes -errno, as musl's __syscall_ret expects. It also returns a second value in x1. */
#define __SYSCALL_LL_E(x) (x)
#define __SYSCALL_LL_O(x) (x)

#define __bsd_syscall(n, ...) do { \
	register long x16 __asm__("x16") = n; \
	__asm__ __volatile__ ("svc #0x80\n\tb.cc 1f\n\tneg x0, x0\n1:" : "+r"(x0), "+r"(x1) : "r"(x16) __VA_ARGS__ : "memory", "cc"); \
	return x0; \
} while (0)

static inline long __syscall0(long n)
{
	register long x0 __asm__("x0") = 0, x1 __asm__("x1") = 0;
	__bsd_syscall(n);
}
static inline long __syscall1(long n, long a)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = 0;
	__bsd_syscall(n);
}
static inline long __syscall2(long n, long a, long b)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b;
	__bsd_syscall(n);
}
extern long __libsystem_vchroot_open_raw(const char *path, int flags, unsigned int mode);

static inline long __syscall3(long n, long a, long b, long c)
{
	if (n == 5)
		return __libsystem_vchroot_open_raw((const char *)a, (int)b, (unsigned int)c);
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b;
	register long x2 __asm__("x2") = c;
	__bsd_syscall(n, , "r"(x2));
}
static inline long __syscall4(long n, long a, long b, long c, long d)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b;
	register long x2 __asm__("x2") = c, x3 __asm__("x3") = d;
	__bsd_syscall(n, , "r"(x2), "r"(x3));
}
