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
extern int getpid(void);
extern int chdir(const char *path);
extern int pipe(int *fds);
extern char *getcwd(char *buf, unsigned long size);
extern int ioctl(int fd, unsigned long cmd, ...);
extern int dup(int fd);
extern int openat(int fd, const char *path, int flags, ...);
extern int kill(int pid, int sig);
extern int dup2(int from, int to);
extern int fcntl(int fd, int cmd, ...);
extern int stat(const char *path, void *st);
extern int lstat(const char *path, void *st);
extern int fstat(int fd, void *st);
extern int gettimeofday(void *tv, void *tz);
extern long pread(int fd, void *buf, unsigned long n, long off);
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
	if (is(m, "farstat")) stat("/", (void *)0x700000000000L); /* each out-pointer leaves the window */
	if (is(m, "farpread")) pread(open("/dev/null", 0), (void *)0x700000000000L, 64, 0);
	if (is(m, "fartz")) { long tv[2]; gettimeofday(tv, (void *)0x700000000000L); }
	if (is(m, "fartv")) gettimeofday((void *)0x700000000000L, 0);
	if (is(m, "farabs")) raw(0x2000074, 0, 0, 0x700000000000L, 0, 0); /* the third argument */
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
	if (is(m, "pnone_store") || is(m, "pnone_load") || is(m, "pnone_cross") || is(m, "pnone_lock")) { /* JIT access to a PROT_NONE host page: aligned, then a misaligned one that runs into it */
		unsigned x = 1;
		p = mmap(0, 0x8000, 3, 0x1002, -1, 0);
		if ((long)p == -1 || mprotect(p + 0x4000, 0x4000, 0) != 0) exit(40);
		if (is(m, "pnone_load")) __asm__ volatile("movl (%1), %0" : "=r"(x) : "r"(p + 0x4000) : "memory");
		else if (is(m, "pnone_lock")) __asm__ volatile("lock xaddl %0, (%1)" : "+r"(x) : "r"(p + 0x4000 - 2) : "memory", "cc");
		else __asm__ volatile("movl %1, (%0)" ::"r"(p + (is(m, "pnone_cross") ? 0x4000 - 2 : 0x4000)), "r"(x) : "memory");
		exit(41); /* the harness must have stopped the guest */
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
	if (is(m, "killother") && (kill(0x7ffffff0, 9999) != -1 || *__error() != 22)) exit(42); /* an invalid signal is EINVAL before any pid policy */
	if (is(m, "killother")) fin("killother: EPERM\n", kill(0x7ffffff0, 15) == -1 ? *__error() : 41); /* a signal for another pid is refused, whatever the pid */
	if (is(m, "killposix")) raw(0x2000025, getpid(), 0, 0, 0, 0); /* BSD (non-POSIX) kill semantics: not forwarded */
	if (is(m, "ioctl_unlisted")) raw(0x2000036, 0, 0x20007401, 0, 0, 0);
	if (is(m, "fcntl_unlisted")) raw(0x200005c, 0, 8, 0, 0, 0);
	if (is(m, "gtod3")) fin("gtod3: EFAULT\n", raw(0x2000074, 0, 0, 1, 0, 0)); /* the third argument is written: a bad one faults */
	if (is(m, "openatfd3")) fin("openatfd3: EBADF\n", openat(3, "in.txt", 0) == -1 ? *__error() : 41); /* an inherited host directory fd is not a base */
	if (is(m, "dup2host")) { /* the target is a host fd the guest did not open (argv[2] is a file; fd 3 is inherited) */
		int fd = argc > 2 ? open(argv[2], 0) : -1;
		if (fd < 4) exit(40);
		fin("dup2host: EBADF\n", dup2(fd, 3) == -1 ? *__error() : 41);
	}
	if (is(m, "dup2stdio")) fin("dup2stdio: EBADF\n", dup2(open(argv[2], 0), 1) == -1 ? *__error() : 41);
	if (is(m, "stdioflags")) { /* no flag change reaches stdio's file description, through fd 1 or any dup of it (dup, F_DUPFD, dup2, a dup of a dup) */
		int one = 1, d = dup(1), e = fcntl(1, 0, 10), f = dup2(1, 20), g = d < 3 ? -1 : dup(d), n = 0;
		if (d < 3 || e < 3 || f != 20 || g < 3) exit(40);
		n += ioctl(1, 0x8004667e, &one) == -1 && *__error() == 9;
		n += ioctl(d, 0x8004667e, &one) == -1 && *__error() == 9;
		n += fcntl(d, 4, 4) == -1 && *__error() == 9;
		n += fcntl(e, 4, 4) == -1 && *__error() == 9;
		n += fcntl(f, 4, 4) == -1 && *__error() == 9;
		n += fcntl(g, 4, 4) == -1 && *__error() == 9;
		n += ioctl(1, 0x20006601) == -1 && *__error() == 9; /* FIOCLEX and FIONCLEX are F_SETFD: refused on stdio as well */
		n += ioctl(1, 0x20006602) == -1 && *__error() == 9;
		fin("stdioflags: EBADF\n", n == 8 ? 9 : 41);
	}
	if (is(m, "devfd")) { /* /dev/fd entries share the harness's stdio descriptions: refused by name, symlink, dot segment, cwd and directory fd */
		int n = 0, d = open("/dev", 0);
		n += open("/dev/stdout", 1) == -1 && *__error() == 13;
		n += open("/dev/fd/1", 1) == -1 && *__error() == 13;
		n += open("/dev/./fd/2", 1) == -1 && *__error() == 13;
		n += argc > 2 && open(argv[2], 1) == -1 && *__error() == 13; /* argv[2]: a symlink to /dev/fd/1 */
		n += d >= 3 && openat(d, "stdin", 0) == -1 && *__error() == 13;
		n += chdir("/dev") == 0 && open("fd/0", 0) == -1 && *__error() == 13;
		n += argc > 3 && open(argv[3], 1) == -1 && *__error() == 13; /* argv[3]: three symlinks to /dev/fd/1 */
		n += argc > 4 && open(argv[4], 1) == -1 && *__error() == 13; /* argv[4]: nine of them, past the follow limit */
		n += argc > 5 && (d = open(argv[5], 0)) >= 3; /* argv[5]: three symlinks to a plain file stay openable */
		n += dup2(1, 20) == 20 && chdir("/dev/fd") == -1 && *__error() == 13; /* the cwd cannot become /dev/fd; a harness started there is devcwd */
		n += argc > 7 && chdir(argv[7]) == 0 && open(argv[6], 1) == -1 && *__error() == 13; /* argv[6]: a dangling symlink whose relative target reaches /dev/fd/77 from its own directory, opened from the deeper argv[7] */
		n += argc > 8 && open(argv[8], 1) == -1 && *__error() == 13; /* argv[8]: nine symlinks to /dev/fd/77, past the follow limit and dangling */
		fin("devfd: EACCES\n", n == 12 ? 13 : 41);
	}
	if (is(m, "devcwd")) { /* run with the harness's own cwd set to /dev/fd; argv[2]: an ordinary directory named like it, holding a file f */
		int n = 0;
		n += open("devcwd-new", 0x201, 0600) == -1 && *__error() == 13; /* O_WRONLY | O_CREAT: the host alone would say ENOENT */
		n += dup2(1, 20) == 20 && open("1", 1) == -1 && *__error() == 13 && open("20", 1) == -1 && *__error() == 13;
		n += argc > 2 && chdir(argv[2]) == 0 && open("f", 0) >= 3; /* a directory that is merely called dev/fd is not the device */
		fin("devcwd: EACCES\n", n == 3 ? 13 : 41);
	}
	if (is(m, "pipefail")) { /* no descriptor slot left: pipe fails with EMFILE, carry and errno intact, and writes nothing */
		int p[2] = { -1, -1 };
		for (int i = 0; i < 100000; i++) if (open("/dev/null", 0) == -1) break;
		if (*__error() != 24) exit(40);
		fin("pipefail: EMFILE\n", pipe(p) == -1 && *__error() == 24 && p[0] == -1 && p[1] == -1 ? 24 : 41);
	}
	if (is(m, "getcwdfit")) { /* a buffer of exactly the path's size ("/" and its NUL) is filled to its last byte and not beyond */
		char b[4] = { 0x55, 0x55, 0x55, 0x55 };
		if (chdir("/") != 0 || getcwd(b, 2) != b) exit(40);
		fin("getcwdfit: ok\n", b[0] == '/' && b[1] == 0 && b[2] == 0x55 ? 0 : 41);
	}
	if (is(m, "setflstdio")) fin("setflstdio: EBADF\n", fcntl(1, 4, 4) == -1 ? *__error() : 41);
	if (is(m, "stathole")) { /* the 144-byte struct ends in an unmapped 4K page: EFAULT and nothing written to the first page */
		p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0) exit(40);
		for (int i = 0; i < 4096; i++) p[i] = 0x55;
		if (stat("/", p + 4096 - 8) != -1) exit(41);
		int e = *__error();
		for (int i = 4096 - 8; i < 4096; i++) if (p[i] != 0x55) exit(42);
		fin("stathole: EFAULT\n", e);
	}
	if (is(m, "preadro")) { /* pread into a read-only 4K page next to a writable one */
		p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || mprotect(p + 4096, 4096, 1) != 0) exit(40);
		if (pread(0, p + 4096, 1, 0) != -1) exit(41);
		fin("preadro: EFAULT\n", *__error());
	}
	if (is(m, "fstatfd3")) { char st[144]; fin("fstatfd3: EBADF\n", fstat(3, st) == -1 ? *__error() : 41); } /* a host fd the guest did not open */
	if (is(m, "gtodhole")) { /* the timezone out-pointer is in an unmapped 4K page */
		long tv[2];
		p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0 || gettimeofday(tv, p + 4096) != -1) exit(40);
		fin("gtodhole: EFAULT\n", *__error());
	}
	if (is(m, "symlink")) { /* argv[2] is a symbolic link to a regular file: lstat sees the link, stat the file */
		unsigned char a[144], b[144];
		if (argc < 3 || lstat(argv[2], a) != 0 || stat(argv[2], b) != 0) exit(40);
		unsigned la = a[4] | a[5] << 8, sa = b[4] | b[5] << 8; /* st_mode, offset 4 */
		fin("symlink: ok\n", (la & 0xf000) == 0xa000 && (sa & 0xf000) == 0x8000 ? 0 : 41);
	}
	exit(2);
	return 0;
}
