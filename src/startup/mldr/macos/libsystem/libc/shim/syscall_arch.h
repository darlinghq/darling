/* SPDX-License-Identifier: GPL-3.0-only */
/* musl's syscall layer for arm64, ppc, i386 and x86_64 Darwin. On failure the kernel returns errno to the next instruction (ppc) or flags it with carry (arm64, i386),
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
#elif defined(__i386__)
#define __SYSCALL_LL_E(x) \
	((union { long long ll; long l[2]; }){ .ll = x }).l[0], \
	((union { long long ll; long l[2]; }){ .ll = x }).l[1]
#define __SYSCALL_LL_O(x) __SYSCALL_LL_E(x)

static inline long __syscall_i386(long n, const long *args, long nargs)
{
	long ret;
	__asm__ __volatile__ (
		"movl %%edi, %%ecx\n"
		"1:\ttestl %%ecx, %%ecx\n\t"
		"jz 2f\n\t"
		"decl %%ecx\n\t"
		"pushl (%%esi,%%ecx,4)\n\t"
		"jmp 1b\n"
		"2:\tpushl $0\n\t"
		"int $0x80\n\t"
		"leal 4(%%esp,%%edi,4), %%esp\n\t"
		"jae 3f\n\t"
		"negl %%eax\n"
		"3:"
		: "=a"(ret)
		: "a"(n), "S"(args), "D"(nargs)
		: "ecx", "edx", "memory", "cc");
	return ret;
}

static inline long __syscall0(long n) { return __syscall_i386(n, 0, 0); }
static inline long __syscall1(long n, long a) { long v[1] = {a}; return __syscall_i386(n, v, 1); }
static inline long __syscall2(long n, long a, long b) { long v[2] = {a, b}; return __syscall_i386(n, v, 2); }
static inline long __syscall3(long n, long a, long b, long c) { long v[3] = {a, b, c}; return __syscall_i386(n, v, 3); }
static inline long __syscall4(long n, long a, long b, long c, long d) { long v[4] = {a, b, c, d}; return __syscall_i386(n, v, 4); }
#elif defined(__x86_64__)
#define __SYSCALL_LL_E(x) (x)
#define __SYSCALL_LL_O(x) (x)

#define __bsd_syscall64(n, ...) do { \
	long __ret; \
	__asm__ __volatile__ ( \
		"syscall\n\t" \
		"jae 1f\n\t" \
		"negq %%rax\n" \
		"1:" \
		: "=a"(__ret) \
		: "a"(0x2000000L + (n)) __VA_ARGS__ \
		: "rcx", "r11", "memory", "cc"); \
	return __ret; \
} while (0)

static inline long __syscall0(long n)
{
	__bsd_syscall64(n);
}
static inline long __syscall1(long n, long a)
{
	__bsd_syscall64(n, , "D"(a));
}
static inline long __syscall2(long n, long a, long b)
{
	__bsd_syscall64(n, , "D"(a), "S"(b));
}
static inline long __syscall3(long n, long a, long b, long c)
{
	__bsd_syscall64(n, , "D"(a), "S"(b), "d"(c));
}
static inline long __syscall4(long n, long a, long b, long c, long d)
{
	register long r10 __asm__("r10") = d;
	__bsd_syscall64(n, , "D"(a), "S"(b), "d"(c), "r"(r10));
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
