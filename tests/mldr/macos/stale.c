/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest for translated-code invalidation: stale A|B|C|D|E|F|G|H|I|N|V [FILE]. It runs a stub returning 11, changes the code
 * under the same address and runs it again. 12 means the new bytes ran, 11 a stale translation.
 *   A replaces the page: x86 MAP_FIXED of FILE (the page arrives executable, no mprotect follows); ppc refuses
 *     MAP_FIXED, so munmap and a fixed vm_allocate
 *   B rewrites it while RW, after running it there, then drops to PROT_READ (neither W nor X requested)
 *   E is B's change on a two-page mprotect with the code in page 2
 *   G rewrites it in place on a page that stays RW, H read()s new code into it: nothing hooks either
 *   I munmaps the page and maps again: first fit gives the same address back, and the new code there must run
 *   N and V map the page a branch already points at: the code on page 1 was run (and compiled) while the page after it
 *     was unmapped, the page is then mapped (N: mmap, V: vm_allocate; i386 and ppc), with no mprotect, and a flag makes the
 *     branch taken
 *   C (munmap), D (vm_deallocate; i386 and ppc) and F (mprotect PROT_NONE) take the page away: the harness must
 *     report a fault, status 70, where a stale translation would return 11
 * No icbi on ppc: the harness must not depend on one. */
#ifdef __ppc__
#include "ppcguest/sys_ppc.h"
#else
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int munmap(void *addr, unsigned long len);
extern int mprotect(void *addr, unsigned long len, int prot);
extern void exit(int code);
extern int open(const char *path, int flags, ...);
extern long write(int fd, const void *buf, unsigned long n);
extern int close(int fd);
extern long read(int fd, void *buf, unsigned long n);
#ifdef __i386__
extern unsigned mach_task_self(void);
extern int vm_allocate(unsigned task, unsigned *addr, unsigned size, int anywhere);
extern int vm_deallocate(unsigned task, unsigned addr, unsigned size);
#endif
#endif

enum { R = 1, RW = 3, RX = 5, ANON_PRIV = 0x1002, FIXED = 0x10, PAGE = 4096 };

static void put_code(unsigned char *p, int v)
{
#ifdef __ppc__
	unsigned w = 0x38600000u | (unsigned)v; /* li r3,v */
	p[0] = w >> 24; p[1] = w >> 16; p[2] = w >> 8; p[3] = w;
	p[4] = 0x4e; p[5] = 0x80; p[6] = 0x00; p[7] = 0x20; /* blr */
#else
	p[0] = 0xb8; p[1] = (unsigned char)v; p[2] = p[3] = p[4] = 0; p[5] = 0xc3; /* mov eax,v; ret */
#endif
}

/* page 1 code at c: if (*flag) goto c + 32 (the next page) else return 11 */
static void put_branch(unsigned char *c, volatile int *flag)
{
	unsigned long a = (unsigned long)flag;
#ifdef __ppc__
	unsigned w[7] = { 0x3c800000u | (a >> 16), 0x60840000u | (a & 0xffff), 0x80840000u, 0x2c040000u, 0x40820010u, 0x3860000bu, 0x4e800020u };
	for (int k = 0; k < 7; k++) { c[4 * k] = w[k] >> 24; c[4 * k + 1] = w[k] >> 16; c[4 * k + 2] = w[k] >> 8; c[4 * k + 3] = w[k]; }
#else
	int i = 0;
	c[i++] = 0xa1; /* mov eax, [flag] */
	for (int k = 0; k < (int)sizeof a; k++) c[i++] = a >> (8 * k);
	c[i++] = 0x85; c[i++] = 0xc0; /* test eax, eax */
	c[i++] = 0x75; c[i] = 32 - (i + 1); i++; /* jnz c + 32 */
	put_code(c + i, 11);
#endif
}

static int call(void *p) { return ((int (*)(void))p)(); }

#ifdef __ppc__
static long trap(long n, long a, long b, long c, long d) /* Mach trap: r0 = -n, r3..r6; execution resumes after the nop */
{
	register long r0 __asm__("r0") = -n;
	register long r3 __asm__("r3") = a, r4 __asm__("r4") = b, r5 __asm__("r5") = c, r6 __asm__("r6") = d;
	__asm__ volatile("sc\n\tnop" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5), "r"(r6) : "memory", "cc", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
#endif

int main(int argc, char **argv)
{
	if (argc < 2) exit(2);
	const char v = argv[1][0];
	unsigned char *p = mmap(0, 2 * PAGE, RW, ANON_PRIV, -1, 0);
	if ((long)p == -1) exit(3);
	if (v == 'N' || v == 'V') {
		volatile int *flag = (volatile int *)p; /* p: the flag page, p + PAGE: the code page, p + 2 PAGE: the page to map */
		unsigned char *code = p + PAGE + PAGE - 32;
		*flag = 0;
		put_branch(code, flag);
		if (mprotect(p + PAGE, PAGE, RX) != 0 || call(code) != 11) exit(4);
		unsigned char *r = 0;
		if (v == 'N') r = mmap(0, PAGE, RW, ANON_PRIV, -1, 0);
		else {
#if defined(__i386__) || defined(__ppc__)
			unsigned at = (unsigned)(unsigned long)(p + 2 * PAGE);
#ifdef __ppc__
			if (trap(10, trap(28, 0, 0, 0, 0), (long)&at, PAGE, 0) != 0) exit(5);
#else
			if (vm_allocate(mach_task_self(), &at, PAGE, 0) != 0) exit(5);
#endif
			r = (unsigned char *)(unsigned long)at;
#else
			exit(2);
#endif
		}
		if (r != p + 2 * PAGE) exit(6);
		put_code(r, 12);
		*flag = 1;
		exit(call(code));
	}
	unsigned char *c = v == 'E' ? p + PAGE : p; /* where the code lives */
	put_code(c, 11);
	if ((v != 'G' && v != 'H' && mprotect(p, 2 * PAGE, RX) != 0) || call(c) != 11) exit(4);
	if (v == 'A') {
#ifdef __ppc__
		unsigned *where = (unsigned *)mmap(0, PAGE, RW, ANON_PRIV, -1, 0); /* vm_allocate's in/out address */
		if ((long)where == -1) exit(5);
		long task = trap(28, 0, 0, 0, 0); /* mach_task_self_ */
		*where = (unsigned)(unsigned long)p;
		if (munmap(p, PAGE) != 0 || trap(10, task, (long)where, PAGE, 0) != 0 || *where != (unsigned)(unsigned long)p) exit(5);
		put_code(p, 12);
		if (mprotect(p, PAGE, RX) != 0) exit(6);
#else
		unsigned char code[8];
		put_code(code, 12);
		int fd = argc > 2 ? open(argv[2], 0x602, 0600) : -1; /* O_RDWR | O_CREAT | O_TRUNC */
		if (fd < 0 || write(fd, code, sizeof code) != (long)sizeof code) exit(7);
		if (mmap(p, PAGE, RX, 2 | FIXED, fd, 0) != p) exit(5);
		close(fd);
#endif
	} else if (v == 'B') {
		if (mprotect(p, PAGE, RW) != 0 || call(p) != 11) exit(5); /* cache the old code while the page is writable */
		put_code(p, 12);
		if (mprotect(p, PAGE, R) != 0) exit(6);
	} else if (v == 'E') {
		if (mprotect(p, 2 * PAGE, RW) != 0 || call(c) != 11) exit(5);
		put_code(c, 12);
		if (mprotect(p, 2 * PAGE, RX) != 0) exit(6);
	} else if (v == 'G') {
		put_code(p, 12);
	} else if (v == 'H') {
		unsigned char code[8];
		put_code(code, 12);
		int fd = argc > 2 ? open(argv[2], 0x602, 0600) : -1; /* O_RDWR | O_CREAT | O_TRUNC */
		if (fd < 0 || write(fd, code, sizeof code) != (long)sizeof code || close(fd) != 0) exit(7);
		fd = open(argv[2], 0);
		if (fd < 0 || read(fd, p, sizeof code) != (long)sizeof code) exit(5);
		close(fd);
	} else if (v == 'I') {
		if (munmap(p, PAGE) != 0) exit(5);
		unsigned char *q = mmap(0, PAGE, RW, ANON_PRIV, -1, 0);
		if (q != p) exit(5);
		put_code(q, 12);
		if (mprotect(q, PAGE, RX) != 0) exit(6);
	} else if (v == 'C') {
		if (munmap(p, PAGE) != 0) exit(5);
	} else if (v == 'D') {
#ifdef __i386__
		if (vm_deallocate(mach_task_self(), (unsigned)(unsigned long)p, PAGE) != 0) exit(5);
#elif defined(__ppc__)
		if (trap(12, trap(28, 0, 0, 0, 0), (long)p, PAGE, 0) != 0) exit(5);
#else
		exit(2);
#endif
	} else if (v == 'F') {
		if (mprotect(p, PAGE, 0) != 0) exit(5);
	} else {
		exit(2);
	}
	exit(call(c));
	return 0;
}
