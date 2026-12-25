/* SPDX-License-Identifier: GPL-3.0-only */
/* i386 guest for the harness negatives: neg MODE. Each mode ends with one syscall outcome the harness must pin. */
extern int write(int fd, const void *buf, unsigned long n);
extern int read(int fd, void *buf, unsigned long n);
extern int close(int fd);
extern int open(const char *path, int flags, ...);
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int munmap(void *addr, unsigned long len);
extern int mprotect(void *addr, unsigned long len, int prot);
extern int *__error(void);
extern void exit(int code);
extern void _exit(int code);

static int is(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static void fin(const char *msg, int code) /* name the outcome on stderr, then exit with it */
{
	unsigned long n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	exit(code);
}

/* int 0x80 with up to five stack words behind a dummy return slot; the result is eax (errno when CF is set) */
static int raw(int n, int a, int b, int c, int d, int e)
{
	int ret;
	__asm__ volatile("pushl %%edi; pushl %%esi; pushl %%edx; pushl %%ecx; pushl %%ebx; pushl $0; int $0x80; addl $24, %%esp"
		: "=a"(ret) : "0"(n), "b"(a), "c"(b), "d"(c), "S"(d), "D"(e) : "memory", "cc");
	return ret;
}

int main(int argc, char **argv)
{
	if (argc < 2) exit(2);
	const char *m = argv[1];
	char *p;
	if (is(m, "badsys")) raw(0xfff, 0, 0, 0, 0, 0);
	if (is(m, "machtrap")) raw(-26, 0, 0, 0, 0, 0); /* a Mach trap number: not forwarded */
	if (is(m, "x64num")) raw(0x2000004, 1, 0, 0, 0, 0); /* an x86_64-style number is not write */
	if (is(m, "select_fds")) raw(93, 1, 0, 0, 0, 0);
	if (is(m, "farptr")) write(1, (const void *)0xfffffffc, 8); /* ends beyond the 4 GiB window */
	if (is(m, "hugeread")) read(0, (void *)0x1000, ~0ul);
	if (is(m, "int81")) __asm__ volatile("int $0x81" ::: "eax", "memory"); /* Mach trap gate */
	if (is(m, "int82")) __asm__ volatile("int $0x82" ::: "eax", "memory"); /* machine-dependent gate */
	if (is(m, "stackhole")) { /* the syscall's argument words are in an unmapped page: EFAULT, then a sane stack again */
		int r;
		__asm__ volatile("movl %%esp, %%esi; movl $0x300000, %%esp; movl $4, %%eax; int $0x80; movl %%esi, %%esp"
			: "=a"(r) : : "esi", "memory", "cc");
		fin("stackhole: EFAULT\n", r == 14 ? 0 : 41);
	}
	if (is(m, "textro")) fin("textro: EFAULT\n", read(0, (void *)main, 1) == -1 ? *__error() : 41); /* code stays read-only after its stubs were rebased */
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
	if (is(m, "nullpath")) fin("nullpath: EFAULT\n", raw(5, 0, 0, 0, 0, 0) == 14 ? 0 : 41);
	if (is(m, "zerolen")) fin("zerolen: ok\n", write(1, (const void *)0xfffffff0, 0) == 0 && read(0, (void *)0xfffffff0, 0) == 0 ? 0 : 41);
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
