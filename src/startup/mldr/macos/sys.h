/* SPDX-License-Identifier: GPL-3.0-only */
/* Raw BSD syscalls for x86_64 macOS, no libSystem. Numbers: class 2 (BSD) = 0x2000000 | n.
 * On error the kernel sets the carry flag and returns errno in rax; we return -errno.
 * rdx can carry a second return value on some syscalls, so it is an in/out operand. */
#ifndef MACMLDR_SYS_H
#define MACMLDR_SYS_H

#include <stdint.h>

#define PROT_READ   0x1
#define PROT_WRITE  0x2
#define PROT_EXEC   0x4
#define MAP_PRIVATE 0x0002
#define MAP_FIXED   0x0010
#define MAP_ANON    0x1000

static inline long sys_call6(long n, long a, long b, long c, long d, long e, long f)
{
	long ret;
	long rdx = c;
	register long r10 __asm__("r10") = d;
	register long r8 __asm__("r8") = e;
	register long r9 __asm__("r9") = f;
	unsigned char err;
	__asm__ volatile("syscall; setc %1"
		: "=a"(ret), "=q"(err), "+d"(rdx)
		: "0"(0x2000000L | n), "D"(a), "S"(b), "r"(r10), "r"(r8), "r"(r9)
		: "rcx", "r11", "memory", "cc");
	return err ? -ret : ret;
}

static inline void sys_exit(long code) { sys_call6(1, code, 0, 0, 0, 0, 0); for (;;) {} }
static inline long sys_read(long fd, void *buf, long n) { return sys_call6(3, fd, (long)buf, n, 0, 0, 0); }
static inline long sys_write(long fd, const void *buf, long n) { return sys_call6(4, fd, (long)buf, n, 0, 0, 0); }
static inline long sys_open(const char *path, long flags) { return sys_call6(5, (long)path, flags, 0, 0, 0, 0); }
static inline long sys_close(long fd) { return sys_call6(6, fd, 0, 0, 0, 0, 0); }
static inline long sys_munmap(void *addr, long len) { return sys_call6(73, (long)addr, len, 0, 0, 0, 0); }
static inline long sys_pread(long fd, void *buf, long n, long off) { return sys_call6(153, fd, (long)buf, n, off, 0, 0); }
static inline long sys_lseek(long fd, long off, long whence) { return sys_call6(199, fd, off, whence, 0, 0, 0); }
static inline long sys_mprotect(void *addr, long len, long prot) { return sys_call6(74, (long)addr, len, prot, 0, 0, 0); }
static inline long sys_mmap(void *addr, long len, long prot, long flags, long fd, long off)
{
	return sys_call6(197, (long)addr, len, prot, flags, fd, off);
}
/* select(0,0,0,0,&tv) is the portable sleep without libSystem */
static inline void sys_sleep(long secs)
{
	long tv[2] = { secs, 0 };
	sys_call6(93, 0, 0, 0, 0, (long)tv, 0);
}

#endif
