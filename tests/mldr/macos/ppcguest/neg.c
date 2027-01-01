/* SPDX-License-Identifier: GPL-3.0-only */
/* ppc guest for the harness negatives: neg MODE. Each mode ends with one syscall outcome the harness must pin. */
extern long write(int, const void *, unsigned long);
extern void exit(int);
static long (*volatile wtab[3])(int, const void *, unsigned long) = { write, write, write }; /* one bind run, skip 0 */
static struct { long (*volatile w)(int, const void *, unsigned long); int pad; void (*volatile e)(int); } prs[3] = { /* interleaved runs, a gap */
	{ write, 0, exit }, { write, 0, exit }, { write, 0, exit } };
#include "sys_ppc.h"
IMPORT(int, pipe, (int *));
IMPORT(char *, getcwd, (char *, unsigned long));
#define pipe pipe_imp
#define getcwd getcwd_imp

static int is(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static void fin(const char *msg, int code) /* name the outcome on stderr, then exit with it */
{
	unsigned long n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	exit(code);
}

static long raw5(long n, long a, long b, long c, long d, long e) /* sc with r0 = n, r3..r7; execution resumes after the nop either way */
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a, r4 __asm__("r4") = b, r5 __asm__("r5") = c, r6 __asm__("r6") = d, r7 __asm__("r7") = e;
	__asm__ volatile("sc\n\tnop" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5), "r"(r6), "r"(r7) : "memory", "cc", "r8", "r9", "r10", "r11", "r12");
	return r3;
}

int main(int argc, char **argv, char **envp)
{
	if (argc < 2) exit(2);
	const char *m = argv[1];
	if (is(m, "badsys")) raw5(0x7fff, 0, 0, 0, 0, 0);
	if (is(m, "machtrap")) raw5(-99, 0, 0, 0, 0, 0); /* an unimplemented Mach trap number: not forwarded */
	if (is(m, "select_fds")) raw5(93, 1, 0, 0, 0, 0);
	if (is(m, "farptr")) write(1, (const void *)0xfffffff0u, 0x20); /* the range leaves the 4 GiB window */
	if (is(m, "hugeread")) read(0, (void *)0x1000, ~0ul);
	if (is(m, "ret5")) return 5; /* main returns: the entry code exits with its value */
	if (is(m, "exit70")) _exit(70);
	if (is(m, "exit256")) _exit(256);
	if (is(m, "nullderef")) fin("nullderef: survived\n", *(volatile int *)0 == 1234 ? 1 : 0);
	if (is(m, "unmapped")) fin("unmapped: EFAULT\n", write(1, (const void *)8, 4) == -1 ? *__error() : 41);
	if (is(m, "hole")) { /* an unmapped 4K page inside a populated 16K host page: the host would accept it */
		char *p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0) exit(40);
		fin("hole: EFAULT\n", write(1, p + 4096, 4) == -1 ? *__error() : 41);
	}
	if (is(m, "so")) { /* write(99) fails, then getpid with no compare between: CR0.SO is set after the first and clear after the second */
		register long r0 __asm__("r0") = 4, r3 __asm__("r3") = 99, r4 __asm__("r4") = (long)"x", r5 __asm__("r5") = 1;
		unsigned cr1, cr2;
		long err, pid;
		__asm__ volatile("sc\n\tnop\n\tmfcr %0\n\tmr %2, r3\n\tli r0, 20\n\tsc\n\tnop\n\tmfcr %1\n\tmr %3, r3"
			: "=&r"(cr1), "=&r"(cr2), "=&r"(err), "=&r"(pid), "+r"(r0), "+r"(r3) : "r"(r4), "r"(r5)
			: "memory", "cc", "r6", "r7", "r8", "r9", "r10", "r11", "r12");
		if (err != 9 || !(cr1 >> 28 & 1)) exit(41);
		fin("so: ok\n", pid > 0 && !(cr2 >> 28 & 1) ? 0 : 42);
	}
	if (is(m, "env")) { /* the host environment reaches envp */
		for (char **e = envp; e && *e; e++) if (is(*e, "PPCG_ENV_PROBE=zebra")) fin("env: ok\n", 0);
		fin("env: missing\n", 41);
	}
	if (is(m, "mmapoff")) { /* argv[2] is a file of 4096 'A' then 4096 'B': offset 4096 must show the second half */
		int fd = argc > 2 ? open(argv[2], 0) : -1;
		const char *p = fd < 3 ? (const char *)-1 : mmap(0, 4096, 1, 2, fd, 4096);
		fin("mmapoff: ok\n", (long)p != -1 && p[0] == 'B' && p[4095] == 'B' ? 0 : 41);
	}
	if (is(m, "write0")) fin("write0: EBADF\n", write(0, "x", 1) == -1 ? *__error() : 41);
	if (is(m, "read1")) { char b[1]; fin("read1: EBADF\n", read(1, b, 1) == -1 ? *__error() : 41); }
	if (is(m, "openhole") || is(m, "selecthole")) { /* a pointer into an unmapped 4K page of a populated host page */
		char *p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0) exit(40);
		if (is(m, "openhole")) fin("openhole: EFAULT\n", open(p + 4096, 0) == -1 ? *__error() : 41);
		fin("selecthole: EFAULT\n", (int)raw5(93, 0, 0, 0, 0, (long)(p + 4096)));
	}
	if (is(m, "mmaplen0")) fin("mmaplen0: EINVAL\n", mmap(0, 0, 3, 0x1002, -1, 0) == (void *)-1 ? *__error() : 41);
	if (is(m, "unalign")) {
		char *p = mmap(0, 4096, 3, 0x1002, -1, 0);
		if ((long)p == -1) exit(40);
		if (munmap(p + 1, 4096) != -1 || *__error() != 22 || mprotect(p + 1, 4096, 1) != -1 || *__error() != 22) exit(41);
		fin("unalign: ok\n", p[0] == 0 ? 0 : 42);
	}
	if (is(m, "errno0")) fin("errno0: ok\n", *__error() == 0 ? 0 : 41); /* the errno cell starts at 0 */
	if (is(m, "rodata")) { /* exits with the errno of a read() into .bss of this image: 14 when the segment is read-only */
		static char buf[8];
		fin("rodata\n", read(0, buf, 1) == -1 ? *__error() : 0);
	}
	if (is(m, "tables")) { /* binds in runs: three slots of one symbol, and interleaved slots with a gap */
		for (int i = 0; i < 3; i++) if (wtab[i](1, "t\n", 2) != 2 || prs[i].w(1, "t\n", 2) != 2) exit(41);
		prs[2].e(0);
	}
	if (is(m, "mmapfd3")) fin("mmapfd3: EBADF\n", mmap(0, 4096, 1, 2, 3, 0) == (void *)-1 ? *__error() : 41);
	if (is(m, "stackalign")) fin("stackalign: ok\n", ((unsigned long)__builtin_frame_address(0) & 15) == 0 ? 0 : 41);
	if (is(m, "wx")) fin("wx: EACCES\n", mmap(0, 4096, 7, 0x1002, -1, 0) == (void *)-1 ? *__error() : 41);
	if (is(m, "badflags")) fin("badflags: EINVAL\n", mmap(0, 4096, 3, 0x1002 | 0x8000, -1, 0) == (void *)-1 ? *__error() : 41);
	if (is(m, "closestdio")) fin("closestdio: EBADF\n", close(1) == -1 ? *__error() : 41);
	if (is(m, "fd3")) fin("fd3: EBADF\n", write(3, "x", 1) == -1 ? *__error() : 41);
	if (is(m, "zerolen")) fin("zerolen: ok\n", write(1, (const void *)0x10, 0) == 0 && read(0, (void *)0x10, 0) == 0 ? 0 : 41);
	if (is(m, "mprot0")) { /* length 0 succeeds, a length inside a page rounds up to it (Darwin) */
		char *p = mmap(0, 4096, 3, 0x1002, -1, 0);
		if ((long)p == -1 || mprotect(p, 0, 1) != 0 || mprotect(p, 1, 1) != 0 || mprotect(p + 1, 1, 1) != -1) exit(40);
		fin("mprot0: ok\n", *__error() == 22 ? 0 : 41);
	}
	if (is(m, "sleep")) { /* neg sleep MILLISECONDS: nanosleep through select */
		long ms = 0;
		for (const char *s = argc > 2 ? argv[2] : ""; *s >= '0' && *s <= '9'; s++) ms = ms * 10 + (*s - '0');
		long ts[2] = { ms / 1000, (ms % 1000) * 1000000 };
		write(1, "sleeping\n", 9);
		if (nanosleep(ts, 0) != 0) exit(40);
		long bad[2] = { 0, 1000000000 };
		fin("sleep: done\n", nanosleep(bad, 0) == -1 && *__error() == 22 ? 0 : 41);
	}
	if (is(m, "killother") && raw5(37, 0x7ffffff0, 9999, 1, 0, 0) != 22) exit(42); /* an invalid signal is EINVAL before any pid policy */
	if (is(m, "killother")) fin("killother: EPERM\n", raw5(37, 0x7ffffff0, 15, 1, 0, 0) == 1 ? 1 : 41); /* a signal for another pid is refused, whatever the pid */
	if (is(m, "killposix")) raw5(37, raw5(20, 0, 0, 0, 0, 0), 0, 0, 0, 0); /* BSD (non-POSIX) kill semantics: r5 is 0 */
	if (is(m, "ioctl_unlisted")) raw5(54, 0, 0x20007401, 0, 0, 0);
	if (is(m, "fcntl_unlisted")) raw5(92, 0, 8, 0, 0, 0);
	if (is(m, "gtod3")) raw5(116, 0, 0, 1, 0, 0);
	if (is(m, "dup2host") || is(m, "dup2stdio")) { /* the target is a host fd the guest did not open (fd 3 is inherited), or a stdio fd */
		long fd = argc > 2 ? raw5(5, (long)argv[2], 0, 0, 0, 0) : -1;
		if (fd < (is(m, "dup2host") ? 4 : 3)) exit(40);
		if (is(m, "dup2host")) fin("dup2host: EBADF\n", raw5(90, fd, 3, 0, 0, 0) == 9 ? 9 : 41);
		fin("dup2stdio: EBADF\n", raw5(90, fd, 1, 0, 0, 0) == 9 ? 9 : 41);
	}
	if (is(m, "openatfd3")) fin("openatfd3: EBADF\n", raw5(463, 3, (long)"in.txt", 0, 0, 0) == 9 ? 9 : 41); /* an inherited host directory fd is not a base */
	if (is(m, "preadhole")) { /* pread into an unmapped 4K page of a populated 16K host page */
		char *p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0) exit(40);
		fin("preadhole: EFAULT\n", raw5(153, 0, (long)(p + 4096), 1, 0, 0) == 14 ? 14 : 41);
	}
	if (is(m, "stdioflags")) { /* no flag change reaches stdio's file description, through fd 1 or any dup of it (dup, F_DUPFD, dup2, a dup of a dup) */
		int one = 1, n = 0;
		long d = raw5(41, 1, 0, 0, 0, 0), e = raw5(92, 1, 0, 10, 0, 0), f = raw5(90, 1, 20, 0, 0, 0), g = d < 3 ? -1 : raw5(41, d, 0, 0, 0, 0);
		if (d < 3 || e < 3 || f != 20 || g < 3) exit(40);
		n += raw5(54, 1, 0x8004667e, (long)&one, 0, 0) == 9;
		n += raw5(54, d, 0x8004667e, (long)&one, 0, 0) == 9;
		n += raw5(92, d, 4, 4, 0, 0) == 9;
		n += raw5(92, e, 4, 4, 0, 0) == 9;
		n += raw5(92, f, 4, 4, 0, 0) == 9;
		n += raw5(92, g, 4, 4, 0, 0) == 9;
		n += raw5(54, 1, 0x20006601, 0, 0, 0) == 9; /* FIOCLEX and FIONCLEX are F_SETFD: refused on stdio as well */
		n += raw5(54, 1, 0x20006602, 0, 0, 0) == 9;
		fin("stdioflags: EBADF\n", n == 8 ? 9 : 41);
	}
	if (is(m, "statbig")) { static char sb[96]; fin("statbig: EOVERFLOW\n", argc > 2 ? (int)raw5(188, (long)argv[2], (long)sb, 0, 0, 0) : 40); } /* argv[2]: an inode above 32 bits */
	if (is(m, "devfd")) { /* /dev/fd entries share the harness's stdio descriptions: refused by name, symlink, dot segment, cwd and directory fd */
		int n = 0;
		long d = raw5(5, (long)"/dev", 0, 0, 0, 0);
		n += raw5(5, (long)"/dev/stdout", 1, 0, 0, 0) == 13;
		n += raw5(5, (long)"/dev/fd/1", 1, 0, 0, 0) == 13;
		n += raw5(5, (long)"/dev/./fd/2", 1, 0, 0, 0) == 13;
		n += argc > 2 && raw5(5, (long)argv[2], 1, 0, 0, 0) == 13; /* argv[2]: a symlink to /dev/fd/1 */
		n += d >= 3 && raw5(463, d, (long)"stdin", 0, 0, 0) == 13;
		n += raw5(12, (long)"/dev", 0, 0, 0, 0) == 0 && raw5(5, (long)"fd/0", 0, 0, 0, 0) == 13;
		n += argc > 3 && raw5(5, (long)argv[3], 1, 0, 0, 0) == 13; /* argv[3]: three symlinks to /dev/fd/1 */
		n += argc > 4 && raw5(5, (long)argv[4], 1, 0, 0, 0) == 13; /* argv[4]: nine of them, past the follow limit */
		long ok = argc > 5 ? raw5(5, (long)argv[5], 0, 0, 0, 0) : -1;
		n += ok >= 3 && raw5(6, ok, 0, 0, 0, 0) == 0; /* argv[5]: three symlinks to a plain file stay openable; an errno is no open descriptor */
		n += argc > 7 && raw5(12, (long)argv[7], 0, 0, 0, 0) == 0 && raw5(5, (long)argv[6], 1, 0, 0, 0) == 13; /* argv[6]: a dangling symlink whose relative target reaches /dev/fd/77 from its own directory, opened from the deeper argv[7] */
		n += argc > 8 && raw5(5, (long)argv[8], 1, 0, 0, 0) == 13; /* argv[8]: nine symlinks to /dev/fd/77, past the follow limit and dangling */
		n += raw5(90, 1, 20, 0, 0, 0) == 20 && raw5(12, (long)"/dev/fd", 0, 0, 0, 0) == 0 && raw5(5, (long)"1", 1, 0, 0, 0) == 13 && raw5(5, (long)"20", 1, 0, 0, 0) == 13; /* bare names in cwd /dev/fd */
		n += raw5(12, (long)"/dev/fd", 0, 0, 0, 0) == 0 && raw5(5, (long)"devfd-new", 0x201, 0600, 0, 0) == 13; /* O_WRONLY | O_CREAT: the host alone would say ENOENT */
		fin("devfd: EACCES\n", n == 13 ? 13 : 41);
	}
	if (is(m, "pipefail")) { /* no descriptor slot left: pipe fails with EMFILE, CR0.SO and errno intact, and writes nothing */
		int p[2] = { -1, -1 };
		for (int i = 0; i < 100000; i++) if (open("/dev/null", 0) == -1) break;
		if (*__error() != 24) exit(40);
		fin("pipefail: EMFILE\n", pipe(p) == -1 && *__error() == 24 && p[0] == -1 && p[1] == -1 ? 24 : 41);
	}
	if (is(m, "getcwdfit")) { /* a buffer of exactly the path's size ("/" and its NUL) is filled to its last byte and not beyond */
		char b[4] = { 0x55, 0x55, 0x55, 0x55 };
		if (raw5(12, (long)"/", 0, 0, 0, 0) != 0 || getcwd(b, 2) != b) exit(40);
		fin("getcwdfit: ok\n", b[0] == '/' && b[1] == 0 && b[2] == 0x55 ? 0 : 41);
	}
	if (is(m, "setflstdio")) fin("setflstdio: EBADF\n", raw5(92, 1, 4, 4, 0, 0) == 9 ? 9 : 41);
	if (is(m, "fstatfd3")) { char st[96]; fin("fstatfd3: EBADF\n", raw5(189, 3, (long)st, 0, 0, 0) == 9 ? 9 : 41); } /* a host fd the guest did not open */
	if (is(m, "stathole")) { /* the 96-byte struct ends in an unmapped 4K page: EFAULT and nothing written to the first page */
		char *p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0) exit(40);
		for (int i = 0; i < 4096; i++) p[i] = 0x55;
		long r = raw5(188, (long)"/", (long)(p + 4096 - 8), 0, 0, 0);
		for (int i = 4096 - 8; i < 4096; i++) if (p[i] != 0x55) exit(42);
		fin("stathole: EFAULT\n", r == 14 ? 14 : 41);
	}
	if (is(m, "statsize")) { /* exactly 96 bytes are written, big endian: st_mode (offset 8) of "/" is a directory */
		unsigned char b[128];
		for (int i = 0; i < 128; i++) b[i] = 0x55;
		if (raw5(188, (long)"/", (long)b, 0, 0, 0) != 0) exit(40);
		for (int i = 96; i < 128; i++) if (b[i] != 0x55) exit(41);
		fin("statsize: ok\n", ((b[8] << 8 | b[9]) & 0xf000) == 0x4000 ? 0 : 42);
	}
	if (is(m, "pread_hi")) { /* the offset is r6:r7: 4 GiB lies beyond the end of argv[2], a dropped high word would read byte 0 */
		char b[4];
		long fd = argc > 2 ? raw5(5, (long)argv[2], 0, 0, 0, 0) : -1;
		if (fd < 3) exit(40);
		fin("pread_hi: ok\n", raw5(153, fd, (long)b, 1, 1, 0) == 0 ? 0 : 41);
	}
	if (is(m, "gtodzone")) { /* the zone pointer must not reach the host: run.sh reads the host thread's slot 8 */
		long tv[2], tz[2];
		fin("gtodzone: ok\n", raw5(116, (long)tv, (long)tz, 0, 0, 0) == 0 ? 0 : 41);
	}
	if (is(m, "gtodhole")) { /* the timezone out-pointer is in an unmapped 4K page */
		long tv[2];
		char *p = mmap(0, 8192, 3, 0x1002, -1, 0);
		if ((long)p == -1 || munmap(p + 4096, 4096) != 0) exit(40);
		fin("gtodhole: EFAULT\n", raw5(116, (long)tv, (long)(p + 4096), 0, 0, 0) == 14 ? 14 : 41);
	}
	if (is(m, "symlink")) { /* argv[2] is a symbolic link to a regular file: lstat sees the link, stat the file */
		unsigned char a[96], b[96];
		if (argc < 3 || raw5(190, (long)argv[2], (long)a, 0, 0, 0) != 0 || raw5(188, (long)argv[2], (long)b, 0, 0, 0) != 0) exit(40);
		fin("symlink: ok\n", ((a[8] << 8 | a[9]) & 0xf000) == 0xa000 && ((b[8] << 8 | b[9]) & 0xf000) == 0x8000 ? 0 : 41);
	}
	exit(2);
	return 0;
}
