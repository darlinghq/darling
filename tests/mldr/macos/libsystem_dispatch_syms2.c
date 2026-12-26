/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone -O2 guest for batch 2 of libdispatch-needed private libSystem symbols. */
#include <stdarg.h>
#include "mach_guest.h"

typedef unsigned long size_t;
typedef long ssize_t;
struct ts { long tv_sec, tv_nsec; };

extern int sigfillset(u32 *set);
extern int sigdelset(u32 *set, int signum);
extern const char *getprogname(void);
extern char **_NSGetProgname(void);
extern int dprintf(int fd, const char *fmt, ...);
extern void vsyslog(int priority, const char *fmt, va_list ap);
extern void syslog(int priority, const char *fmt, ...);
extern char *mach_error_string(i32 kr);
extern int malloc_engaged_nano(void);
extern int posix_memalign(void **memptr, size_t alignment, size_t size);
extern size_t malloc_size(const void *p);
extern void *realloc(void *p, size_t n);
extern void free(void *p);
extern int sysctl(const int *name, unsigned int namelen, void *oldp, size_t *oldlenp, void *newp, size_t newlen);
extern int sysctlbyname(const char *name, void *oldp, size_t *oldlenp, void *newp, size_t newlen);
extern i32 mach_get_times(u64 *abs_time, u64 *cont_time, struct ts *tp);

extern int *__error(void);
extern int pipe(int fds[2]);
extern int dup(int fd);
extern int dup2(int oldfd, int newfd);
extern int close(int fd);
extern ssize_t read(int fd, void *buf, size_t n);
extern void *memset(void *dst, int c, size_t n);
extern void *memcpy(void *dst, const void *src, size_t n);
extern int strcmp(const char *a, const char *b);
extern const char *strstr(const char *hay, const char *needle);
extern size_t strlen(const char *s);

enum { ENOENT = 2, EBADF = 9, ENOMEM = 12, EFAULT = 14, EINVAL = 22, SIGUSR1 = 30, NSIG = 32 };

static void call_vsyslog(int prio, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vsyslog(prio, fmt, ap);
	va_end(ap);
}

static size_t read_all_pipe(int rfd, char *buf, size_t cap)
{
	size_t off = 0;
	while (off + 1 < cap) {
		ssize_t r = read(rfd, buf + off, cap - 1 - off);
		if (r <= 0) break;
		off += (size_t)r;
	}
	buf[off] = 0;
	return off;
}

static int test_dprintf(void)
{
	int p[2];
	if (pipe(p) != 0) return 0;
	int n1 = dprintf(p[1], "hi=%d:%s", 42, "ok");
	close(p[1]);
	char buf[64];
	size_t r1 = read_all_pipe(p[0], buf, sizeof buf);
	close(p[0]);
	if (n1 != 8 || r1 != 8 || strcmp(buf, "hi=42:ok") != 0) return 0;

	/* >4KB line exercising vasprintf fallback */
	static char big[5000];
	memset(big, 'A', sizeof big - 1);
	big[0] = '[';
	big[sizeof big - 2] = ']';
	big[sizeof big - 1] = 0;
	if (pipe(p) != 0) return 0;
	int n2 = dprintf(p[1], "L:%s", big);
	close(p[1]);
	static char big_out[5200];
	size_t r2 = read_all_pipe(p[0], big_out, sizeof big_out);
	close(p[0]);
	if (n2 != (int)(sizeof big + 1) || r2 != (size_t)n2) return 0;
	if (big_out[0] != 'L' || big_out[1] != ':' || big_out[2] != '[' || big_out[r2 - 1] != ']') return 0;

	*__error() = 0;
	int bad = dprintf(-1, "x");
	return bad == -1 && *__error() == EBADF;
}

static int test_syslog(void)
{
	int saved = dup(2);
	int p[2];
	if (saved < 0 || pipe(p) != 0) return 0;
	if (dup2(p[1], 2) < 0) return 0;
	close(p[1]);

	*__error() = ENOENT;
	syslog(5, "hello %s (%m)", "world");
	int err_after_syslog = *__error();
	call_vsyslog(3, "vmsg=%d", 99);
	call_vsyslog(4, 0); /* NULL fmt must not crash */

	static char long_msg[700];
	memset(long_msg, 'B', sizeof long_msg - 1);
	long_msg[sizeof long_msg - 1] = 0;
	syslog(6, "LONG:%s", long_msg);

	dup2(saved, 2);
	close(saved);

	static char cap[2048];
	size_t got = read_all_pipe(p[0], cap, sizeof cap);
	close(p[0]);

	if (err_after_syslog != ENOENT || got == 0) return 0;
	if (!strstr(cap, "<NOTICE> dsyms2: ")) return 0;
	if (!strstr(cap, "hello world (No such file or directory)\n")) return 0;
	if (!strstr(cap, "<ERR> ")) return 0;
	if (!strstr(cap, "vmsg=99\n")) return 0;
	if (!strstr(cap, "<INFO> ")) return 0;
	if (!strstr(cap, "LONG:BBBBBBBB")) return 0;
	return 1;
}

static int test_posix_memalign(void)
{
	void *sentinel = (void *)0x12345678ULL;
	void *p = sentinel;
	*__error() = 42;
	if (posix_memalign(0, 16, 16) != EINVAL || *__error() != 42) return 0;
	if (posix_memalign(&p, 0, 16) != EINVAL || p != sentinel || *__error() != 42) return 0;
	if (posix_memalign(&p, 4, 16) != EINVAL || p != sentinel || *__error() != 42) return 0;
	if (posix_memalign(&p, 24, 16) != EINVAL || p != sentinel || *__error() != 42) return 0;
	if (posix_memalign(&p, 16384, (size_t)1 << 63) != ENOMEM || p != sentinel || *__error() != 42) return 0;

	/* 16-byte alignment (small path) + size == 0 */
	void *p16 = 0, *pz = 0;
	if (posix_memalign(&p16, 16, 40) != 0 || !p16 || ((unsigned long)p16 & 15)) return 0;
	if (posix_memalign(&pz, 16, 0) != 0 || !pz || ((unsigned long)pz & 15)) return 0;
	free(p16);
	free(pz);

	/* 16K and 64K alignments (ST_ALIGNED path) + size == 0 */
	void *p16k = 0, *p64k = 0, *pz16k = 0;
	if (posix_memalign(&p16k, 16384, 1234) != 0 || !p16k || ((unsigned long)p16k & 16383)) return 0;
	if (malloc_size(p16k) < 1234) return 0;
	memset(p16k, 0x5a, 1234);

	if (posix_memalign(&p64k, 65536, 70000) != 0 || !p64k || ((unsigned long)p64k & 65535)) return 0;
	if (malloc_size(p64k) < 70000) return 0;
	((unsigned char *)p64k)[0] = 0x33;
	((unsigned char *)p64k)[69999] = 0x77;

	if (posix_memalign(&pz16k, 16384, 0) != 0 || !pz16k || ((unsigned long)pz16k & 16383)) return 0;
	free(pz16k);

	/* realloc shrink keeps ptr & contents */
	void *shrunk = realloc(p16k, 100);
	if (shrunk != p16k || ((unsigned char *)shrunk)[99] != 0x5a) return 0;

	/* realloc grow copies contents and frees ST_ALIGNED */
	size_t oldsz = malloc_size(p64k);
	void *grown = realloc(p64k, oldsz + 4096);
	if (!grown || ((unsigned char *)grown)[0] != 0x33 || ((unsigned char *)grown)[69999] != 0x77) return 0;

	free(shrunk);
	free(grown);
	return *__error() == 42;
}

static int test_sysctl(void)
{
	int mib[2] = { 1, 65 }; /* CTL_KERN, KERN_OSVERSION */
	char os[64];
	size_t osz = sizeof os;
	if (sysctl(mib, 2, os, &osz, 0, 0) != 0 || osz == 0 || os[0] == 0) return 0;

	size_t qsz = 0;
	if (sysctl(mib, 2, 0, &qsz, 0, 0) != 0 || qsz == 0) return 0;
	char tiny[1];
	size_t tinysz = 1;
	*__error() = 0;
	if (sysctl(mib, 2, tiny, &tinysz, 0, 0) != -1 || *__error() != ENOMEM) return 0;

	int badmib[2] = { 999, 999 };
	size_t bsz = sizeof os;
	if (sysctl(badmib, 2, os, &bsz, 0, 0) != -1) return 0;

	const char *names[3] = { "hw.logicalcpu_max", "hw.physicalcpu_max", "hw.activecpu" };
	for (int i = 0; i < 3; i++) {
		u32 val = 0;
		size_t valsz = 8; /* larger buffer: kernel must write exact sizeof(u32) == 4 */
		if (sysctlbyname(names[i], &val, &valsz, 0, 0) != 0) return 0;
		if (valsz != sizeof(u32) || val < 1) return 0;
	}

	u32 tmp = 0;
	size_t tsz = sizeof tmp;
	*__error() = 0;
	if (sysctlbyname(0, &tmp, &tsz, 0, 0) != -1 || *__error() != EFAULT) return 0;
	*__error() = 0;
	if (sysctlbyname("", &tmp, &tsz, 0, 0) != -1 || *__error() != ENOENT) return 0;
	*__error() = 0;
	if (sysctlbyname("no.such.mib.xyz", &tmp, &tsz, 0, 0) != -1 || *__error() != ENOENT) return 0;
	return 1;
}

static int test_mach_get_times(void)
{
	if (mach_get_times(0, 0, 0) != 0) return 0;
	u64 a = 0, c = 0;
	struct ts tp = { 0, 0 };
	if (mach_get_times(&a, 0, 0) != 0 || a == 0) return 0;
	if (mach_get_times(0, &c, 0) != 0 || c == 0) return 0;
	if (mach_get_times(0, 0, &tp) != 0 || tp.tv_sec < 1700000000L || tp.tv_nsec < 0 || tp.tv_nsec >= 1000000000L) return 0;
	a = 0; c = 0; tp.tv_sec = 0; tp.tv_nsec = 0;
	if (mach_get_times(&a, &c, &tp) != 0) return 0;
	if (a == 0 || c < a || tp.tv_sec < 1700000000L || tp.tv_nsec < 0 || tp.tv_nsec >= 1000000000L) return 0;
	return 1;
}

int main(void)
{
	u32 s = 0;
	*__error() = 42;
	int sf_ok = sigfillset(&s) == 0 && s == 0xffffffffu && *__error() == 42;
	int sf_null = sigfillset(0) == -1 && *__error() == EINVAL;
	outn("sigfillset_ok", sf_ok && sf_null);

	*__error() = 42;
	int sd_ok = sigdelset(&s, 1) == 0 && s == 0xfffffffeu &&
		sigdelset(&s, SIGUSR1) == 0 && !(s & (1u << (SIGUSR1 - 1))) &&
		sigdelset(&s, NSIG) == 0 && !(s & (1u << 31)) && *__error() == 42;
	u32 snap = s;
	int sd_err = sigdelset(0, 1) == -1 && *__error() == EINVAL;
	*__error() = 0; sd_err = sd_err && sigdelset(&s, 0) == -1 && *__error() == EINVAL && s == snap;
	*__error() = 0; sd_err = sd_err && sigdelset(&s, -1) == -1 && *__error() == EINVAL && s == snap;
	*__error() = 0; sd_err = sd_err && sigdelset(&s, 33) == -1 && *__error() == EINVAL && s == snap;
	outn("sigdelset_ok", sd_ok && sd_err);

	const char *pn_init = getprogname();
	if (pn_init != *_NSGetProgname()) { outn("getprogname_ok", 0); _exit(0); }
	char *fake_prog = "dsyms2";
	*_NSGetProgname() = fake_prog;
	const char *pn = getprogname();
	outn("getprogname_ok", pn != 0 && pn == fake_prog && strcmp(pn, "dsyms2") == 0);

	outn("dprintf_ok", test_dprintf());
	outn("syslog_ok", test_syslog());

	const char *m0 = mach_error_string(0);
	const char *m4 = mach_error_string(4);
	const char *mv = mach_error_string(0x10000005);
	const char *m6 = mach_error_string(0x10000006);
	const char *mi = mach_error_string(0x10000007);
	const char *mh = mach_error_string(0x10000010);
	const char *mt = mach_error_string(0x10004003);
	const char *mu = mach_error_string(0x7fffffff);
	outn("mach_error_string_ok", m0 && m4 && mv && m6 && mi && mh && mt && mu &&
		m0[0] && m4[0] && mt[0] &&
		strcmp(mv, "ipc send invalid voucher") == 0 &&
		strcmp(m6, "unknown mach error") == 0 &&
		strcmp(mi, "ipc send interrupted") == 0 &&
		strcmp(mh, "ipc send invalid header") == 0 &&
		strcmp(mu, "unknown mach error") == 0);

	outn("malloc_engaged_nano_zero", malloc_engaged_nano() == 0);
	outn("posix_memalign_ok", test_posix_memalign());
	outn("sysctl_ok", test_sysctl());
	outn("mach_get_times_ok", test_mach_get_times());

	_exit(0);
	return 0;
}
