/* SPDX-License-Identifier: GPL-3.0-only */
/* x86_64 guest for the harness negatives: neg MODE. Each mode ends with one syscall outcome the harness must pin. */
extern long write(int fd, const void *buf, unsigned long n);
extern long read(int fd, void *buf, unsigned long n);
extern int close(int fd);
extern int open(const char *path, int flags, ...);
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long off);
extern int munmap(void *addr, unsigned long len);
extern int mprotect(void *addr, unsigned long len, int prot);
extern int *__error(void);
extern void exit(int code);
extern void _exit(int code);
extern void binder(void) __asm__("_dyld_stub_bindX"); /* run.sh renames the import to the stub a lazy bind would enter */

static int is(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static void fin(const char *msg, int code) /* name the outcome on stderr, then exit with it */
{
	unsigned long n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	exit(code);
}

static long raw(long n, long a, long b, long c, long d, long e)
{
	long ret;
	register long r10 __asm__("r10") = d, r8 __asm__("r8") = e;
	__asm__ volatile("syscall" : "=a"(ret) : "0"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8) : "rcx", "r11", "memory", "cc");
	return ret;
}

int main(int argc, char **argv)
{
	if (argc < 2) exit(2);
	const char *m = argv[1];
	char *p;
	if (is(m, "badsys")) raw(0x2000fff, 0, 0, 0, 0, 0);
	if (is(m, "machclass")) raw(0x100001a, 0, 0, 0, 0, 0); /* a Mach trap number: not forwarded */
	if (is(m, "linuxnum")) raw(1, 0, 0, 0, 0, 0);
	if (is(m, "select_fds")) raw(0x200005d, 1, 0, 0, 0, 0);
	if (is(m, "binder")) binder();
	if (is(m, "farptr")) write(1, (const void *)0x700000000000L, 4);
	if (is(m, "hugeread")) read(0, (void *)0x1000, ~0ul);
	if (is(m, "ret5")) return 5; /* main returns: the start glue exits with its value */
	if (is(m, "exit70")) _exit(70);
	if (is(m, "exit256")) _exit(256);
	if (is(m, "hole")) { /* an unmapped 4K page inside a populated 16K host page: the host would accept it */
		p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0) exit(40);
		if (write(1, p + 4096, 4) != -1) exit(41);
		fin("hole: EFAULT\n", *__error());
	}
	if (is(m, "roread")) { /* read into a read-only 4K page next to a writable one */
		p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || mprotect(p + 4096, 4096, 1) != 0) exit(40);
		if (read(0, p + 4096, 1) != -1) exit(41);
		fin("roread: EFAULT\n", *__error());
	}
	if (is(m, "wx")) fin("wx: EACCES\n", mmap(0, 4096, 7, 0x1002, -1, 0) == (void *)-1 ? *__error() : 41);
	if (is(m, "badflags")) fin("badflags: EINVAL\n", mmap(0, 4096, 3, 0x1002 | 0x8000, -1, 0) == (void *)-1 ? *__error() : 41);
	if (is(m, "closestdio")) fin("closestdio: EBADF\n", close(1) == -1 ? *__error() : 41);
	if (is(m, "fd3")) fin("fd3: EBADF\n", write(3, "x", 1) == -1 ? *__error() : 41);
	if (is(m, "nullpath")) fin("nullpath: EFAULT\n", raw(0x2000005, 0, 0, 0, 0, 0) == 14 ? 0 : 41);
	if (is(m, "zerolen")) fin("zerolen: ok\n", write(1, (const void *)0x700000000000L, 0) == 0 && read(0, (void *)0x700000000000L, 0) == 0 ? 0 : 41);
	if (is(m, "mprot0")) { /* length 0 succeeds, a length inside a page rounds up to it (Darwin) */
		p = mmap(0, 4096, 3, 0x1002, -1, 0);
		if ((long)p == -1 || mprotect(p, 0, 1) != 0 || mprotect(p, 1, 1) != 0 || mprotect(p + 1, 1, 1) != -1) exit(40);
		fin("mprot0: ok\n", *__error() == 22 ? 0 : 41);
	}
	if (is(m, "fixed_ok")) { /* MAP_FIXED on a fresh range, then over an existing page (which comes back zeroed) */
		p = mmap(0, 4096, 3, 0x1002, -1, 0);
		if ((long)p == -1) exit(40);
		char *f = mmap(p + 0x100000, 4096, 3, 0x1012, -1, 0);
		if (f != p + 0x100000) exit(41);
		p[0] = 7; f[0] = 9;
		if (mmap(p, 4096, 3, 0x1012, -1, 0) != p || p[0] != 0 || f[0] != 9) exit(42);
		fin("fixed_ok: ok\n", 0);
	}
	if (is(m, "fixed_refused")) { /* a host-refused MAP_FIXED (read-only fd with a shared PROT_WRITE map; a directory) keeps the old page */
		int fd = argc > 2 ? open(argv[2], 0) : -1, dd = open("/", 0);
		char *b = mmap(0, 32768, 3, 0x1002, -1, 0);
		if (fd < 3 || dd < 3 || (long)b == -1) exit(40);
		char *q = (char *)(((unsigned long)b + 16383) & ~16383ul);
		q[0] = 7;
		if (mmap(q, 16384, 3, 0x11, fd, 0) != (void *)-1 || *__error() != 13 || q[0] != 7) exit(41);
		if (mmap(q, 4096, 1, 0x12, dd, 0) != (void *)-1 || *__error() != 19 || q[0] != 7) exit(42);
		fin("fixed_refused: kept\n", 0);
	}
	if (is(m, "fixed_fail")) { /* a refused MAP_FIXED leaves the old page alone (argv[2] is a readable file) */
		int fd = argc > 2 ? open(argv[2], 0) : -1;
		p = mmap(0, 4096, 3, 0x1002, -1, 0);
		if (fd < 3 || (long)p == -1) exit(40);
		p[0] = 7;
		if (mmap(p, 4096, 1, 0x12, fd, 1) != (void *)-1 || *__error() != 22) exit(41);
		fin("fixed_fail: EINVAL kept\n", p[0] == 7 ? 0 : 42);
	}
	exit(2);
	return 0;
}
