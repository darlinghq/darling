/* SPDX-License-Identifier: GPL-3.0-only */
/* Raw BSD syscalls for arm64 macOS, no libSystem calls. Syscall number in x16, args in x0-x5,
 * `svc #0x80`. On error the kernel sets the carry flag and returns errno in x0; we return -errno.
 * x1 can carry a second return value, so it is an in/out operand. */
#ifndef MACMLDR_SYS_ARM64_H
#define MACMLDR_SYS_ARM64_H

#include <stdint.h>

#define PROT_READ   0x1
#define PROT_WRITE  0x2
#define PROT_EXEC   0x4
#define MAP_PRIVATE 0x0002
#define MAP_FIXED   0x0010
#define MAP_ANON    0x1000

static inline long sys_call6(long n, long a, long b, long c, long d, long e, long f)
{
	register long x0 __asm__("x0") = a;
	register long x1 __asm__("x1") = b;
	register long x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e;
	register long x5 __asm__("x5") = f;
	register long x16 __asm__("x16") = n; /* the kernel preserves x16 */
	unsigned long err;
	__asm__ volatile("svc #0x80\n\tcset %2, cs"
		: "+r"(x0), "+r"(x1), "=&r"(err)
		: "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x16)
		: "memory", "cc");
	return err ? -x0 : x0;
}

static inline void sys_exit(long code) { sys_call6(1, code, 0, 0, 0, 0, 0); for (;;) {} }
static inline long sys_read(long fd, void *buf, long n) { return sys_call6(3, fd, (long)buf, n, 0, 0, 0); }
static inline long sys_write(long fd, const void *buf, long n) { return sys_call6(4, fd, (long)buf, n, 0, 0, 0); }
static inline long sys_open(const char *path, long flags) { return sys_call6(5, (long)path, flags, 0, 0, 0, 0); }
static inline long sys_close(long fd) { return sys_call6(6, fd, 0, 0, 0, 0, 0); }
static inline long sys_mprotect(void *addr, long len, long prot) { return sys_call6(74, (long)addr, len, prot, 0, 0, 0); }
static inline long sys_munmap(void *addr, long len) { return sys_call6(73, (long)addr, len, 0, 0, 0, 0); }
static inline long sys_pread(long fd, void *buf, long n, long off) { return sys_call6(153, fd, (long)buf, n, off, 0, 0); }
static inline long sys_lseek(long fd, long off, long whence) { return sys_call6(199, fd, off, whence, 0, 0, 0); }
static inline long sys_mmap(void *addr, long len, long prot, long flags, long fd, long off)
{
	return sys_call6(197, (long)addr, len, prot, flags, fd, off);
}
/* select(0,0,0,0,&tv) is the sleep that needs no libSystem */
static inline void sys_sleep(long secs)
{
	long tv[2] = { secs, 0 };
	sys_call6(93, 0, 0, 0, 0, (long)tv, 0);
}

#endif
