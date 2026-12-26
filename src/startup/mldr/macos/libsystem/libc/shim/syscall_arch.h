/* SPDX-License-Identifier: GPL-3.0-only */
/* musl's syscall layer for Darwin (arm64 svc #0x80, x86_64 syscall, i386 int $0x80). The kernel flags failure with the carry
 * flag and returns errno in the result register, so a failure becomes -errno, as musl's __syscall_ret expects. */
#ifdef __i386__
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
static inline long __syscall3(long n, long a, long b, long c)
{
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
