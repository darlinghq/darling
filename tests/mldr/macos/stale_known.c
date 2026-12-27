/* SPDX-License-Identifier: GPL-3.0-only */
/* Reproducers for the translated-code cases known-issues.md lists as open. Not run by any suite: stale_known MODE FILE.
 * x86_64 and i386 guests, built like stale.c. Each mode exits with the status a real macOS process would get:
 *   S  code changed through a second MAP_SHARED mapping of the file: 12 wanted, 11 seen
 *   F  the same with clflush and cpuid after the store: 12 wanted, 11 seen
 *   P  code changed with pwrite to the mapped file: 12 wanted, 11 seen
 *   X  RX page changed to PROT_READ, then called: a fault (status 70) wanted, 11 seen */
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int mprotect(void *addr, unsigned long len, int prot);
extern void exit(int code);
extern int open(const char *path, int flags, ...);
extern long write(int fd, const void *buf, unsigned long n);
extern long pwrite(int fd, const void *buf, unsigned long n, long long off);

enum { RW = 3, RX = 5, SHARED = 1, ANON_PRIV = 0x1002, HOST_PAGE = 4 * 4096 };

static void put_code(unsigned char *p, int v) { p[0] = 0xb8; p[1] = (unsigned char)v; p[2] = p[3] = p[4] = 0; p[5] = 0xc3; }
static int call(void *p) { return ((int (*)(void))p)(); }

int main(int argc, char **argv)
{
	if (argc < 2) exit(2);
	const char m = argv[1][0];
	unsigned char *p;
	if (m == 'X') {
		p = mmap(0, HOST_PAGE, RW, ANON_PRIV, -1, 0);
		if ((long)p == -1) exit(3);
		put_code(p, 11);
		if (mprotect(p, 4096, RX) != 0 || call(p) != 11 || mprotect(p, 4096, 1) != 0) exit(4);
		exit(call(p));
	}
	if (argc < 3) exit(2);
	static unsigned char zeros[HOST_PAGE];
	put_code(zeros, 11);
	int fd = open(argv[2], 0x602, 0600); /* O_RDWR | O_CREAT | O_TRUNC */
	if (fd < 0 || write(fd, zeros, sizeof zeros) != (long)sizeof zeros) exit(5);
	p = mmap(0, HOST_PAGE, RX, SHARED, fd, 0);
	unsigned char *q = mmap(0, HOST_PAGE, RW, SHARED, fd, 0); /* a second view of the same pages */
	if ((long)p == -1 || (long)q == -1 || call(p) != 11) exit(6);
	if (m == 'P') {
		unsigned char code[8];
		put_code(code, 12);
		if (pwrite(fd, code, sizeof code, 0) != (long)sizeof code) exit(7);
	} else {
		put_code(q, 12);
		if (m == 'F') __asm__ volatile("clflush (%0)\n\tmfence\n\tclflush (%1)\n\tmfence\n\txor %%eax,%%eax\n\tcpuid" : : "r"(p), "r"(q) : "eax", "ebx", "ecx", "edx", "memory");
	}
	exit(call(p));
	return 0;
}
