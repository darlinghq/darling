/* SPDX-License-Identifier: GPL-3.0-only */
/* musl's syscall layer for arm64 and ppc Darwin. On failure the kernel returns errno to the next instruction,
 * so a failure becomes -errno as musl's __syscall_ret expects. */
#if defined(__ppc__) || defined(__powerpc__)
/* Big-endian 32-bit Darwin PPC: r0 = number, r3..r8 = args, `sc` skips the next instruction on success
 * and returns errno in r3 to the next instruction on failure. */
#define __SYSCALL_LL_E(x) \
	((union { long long ll; unsigned long l[2]; }){ .ll = (x) }).l[0], \
	((union { long long ll; unsigned long l[2]; }){ .ll = (x) }).l[1]
#define __SYSCALL_LL_O(x) __SYSCALL_LL_E((x))

static inline long __syscall0(long n)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = 0;
	__asm__ __volatile__("sc\n\tneg %1, %1"
		: "+r"(r0), "+r"(r3)
		:: "memory", "cr0", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
static inline long __syscall1(long n, long a)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a;
	__asm__ __volatile__("sc\n\tneg %1, %1"
		: "+r"(r0), "+r"(r3)
		:: "memory", "cr0", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
static inline long __syscall2(long n, long a, long b)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a;
	register long r4 __asm__("r4") = b;
	__asm__ __volatile__("sc\n\tneg %1, %1"
		: "+r"(r0), "+r"(r3), "+r"(r4)
		:: "memory", "cr0", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
static inline long __syscall3(long n, long a, long b, long c)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a;
	register long r4 __asm__("r4") = b;
	register long r5 __asm__("r5") = c;
	__asm__ __volatile__("sc\n\tneg %1, %1"
		: "+r"(r0), "+r"(r3), "+r"(r4), "+r"(r5)
		:: "memory", "cr0", "r6", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
static inline long __syscall4(long n, long a, long b, long c, long d)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a;
	register long r4 __asm__("r4") = b;
	register long r5 __asm__("r5") = c;
	register long r6 __asm__("r6") = d;
	__asm__ __volatile__("sc\n\tneg %1, %1"
		: "+r"(r0), "+r"(r3), "+r"(r4), "+r"(r5), "+r"(r6)
		:: "memory", "cr0", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
static inline long __syscall5(long n, long a, long b, long c, long d, long e)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a;
	register long r4 __asm__("r4") = b;
	register long r5 __asm__("r5") = c;
	register long r6 __asm__("r6") = d;
	register long r7 __asm__("r7") = e;
	__asm__ __volatile__("sc\n\tneg %1, %1"
		: "+r"(r0), "+r"(r3), "+r"(r4), "+r"(r5), "+r"(r6), "+r"(r7)
		:: "memory", "cr0", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
static inline long __syscall6(long n, long a, long b, long c, long d, long e, long f)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a;
	register long r4 __asm__("r4") = b;
	register long r5 __asm__("r5") = c;
	register long r6 __asm__("r6") = d;
	register long r7 __asm__("r7") = e;
	register long r8 __asm__("r8") = f;
	__asm__ __volatile__("sc\n\tneg %1, %1"
		: "+r"(r0), "+r"(r3), "+r"(r4), "+r"(r5), "+r"(r6), "+r"(r7), "+r"(r8)
		:: "memory", "cr0", "r9", "r10", "r11", "r12");
	return r3;
}
#else
/* arm64 Darwin: BSD syscalls in x16 through svc #0x80; carry flag marks failure with errno in x0. */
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
#endif
