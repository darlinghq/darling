/* SPDX-License-Identifier: GPL-3.0-only */
/* ppc guest for the harness negatives: neg MODE. Each mode ends with one syscall outcome the harness must pin. */
extern long write(int, const void *, unsigned long);
extern void exit(int);
static long (*volatile wtab[3])(int, const void *, unsigned long) = { write, write, write }; /* one bind run, skip 0 */
static struct { long (*volatile w)(int, const void *, unsigned long); int pad; void (*volatile e)(int); } prs[3] = { /* interleaved runs, a gap */
	{ write, 0, exit }, { write, 0, exit }, { write, 0, exit } };
#include "sys_ppc.h"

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
	if (is(m, "machtrap")) raw5(-28, 0, 0, 0, 0, 0); /* a Mach trap number: not forwarded */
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
	exit(2);
	return 0;
}
