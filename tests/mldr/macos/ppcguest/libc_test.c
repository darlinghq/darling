/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 C program run on both native arm64 and ppc/Dolphin for D0 differential comparison.
 * Modes:
 *   main DIR SYMLINK_PATH  - exercises malloc/stdio/qsort/strtod/setjmp/getenv/getentropy/fs/iovec/atexit
 *   tty  PTY_SLAVE_PATH    - exercises isatty(fd) and TIOCGETA BE 44B <-> LE 72B termios translation
 *   tz                     - time, localtime(_r), gmtime(_r), difftime, tzset, tzname, timezone, mktime and strftime in the zone TZ names */
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#if !defined(__ppc__) && !defined(__powerpc__)
struct ls_iovec;
#else
struct ls_iovec { void *iov_base; unsigned long iov_len; };
#endif

#if defined(__ppc__) || defined(__powerpc__)
/* ppc ld64 cannot emit stubs with compressed dyld info, so bind dylib calls through data pointers. */
extern int mkdir(const char *, unsigned int);
extern int rmdir(const char *);
extern int rename(const char *, const char *);
extern long readlink(const char *, char *, unsigned long);
extern int ftruncate(int, long long);
extern unsigned int umask(unsigned int);
extern int issetugid(void);
extern long readv(int, const struct ls_iovec *, int);
extern long writev(int, const struct ls_iovec *, int);
extern int getentropy(void *, unsigned long);
extern int ioctl(int, unsigned long, ...);
extern unsigned long malloc_size(const void *);
extern int *__error(void);
#define TIOCGETA_REQ 0x402c7413ul
struct guest_termios {
	unsigned int c_iflag, c_oflag, c_cflag, c_lflag;
	unsigned char c_cc[20];
	unsigned int c_ispeed, c_ospeed;
};
_Static_assert(sizeof(struct guest_termios) == 44, "ppc termios must be 44 bytes");

#define IMP(name) static __typeof__(name) *volatile name##_imp = name
IMP(malloc); IMP(calloc); IMP(realloc); IMP(free);
IMP(printf); IMP(snprintf); IMP(fopen); IMP(fwrite); IMP(fread);
IMP(fseek); IMP(fseeko); IMP(ftell); IMP(ftello); IMP(fclose);
IMP(qsort); IMP(bsearch); IMP(strtol); IMP(strtoul); IMP(strtoll); IMP(strtod);
IMP(setjmp); IMP(longjmp); IMP(getenv); IMP(isatty); IMP(atexit);
IMP(strcmp); IMP(strlen); IMP(memcmp); IMP(memset); IMP(memcpy);
IMP(open); IMP(close); IMP(lseek); IMP(unlink); IMP(write);
IMP(mkdir); IMP(rmdir); IMP(rename); IMP(readlink); IMP(ftruncate);
IMP(umask); IMP(issetugid); IMP(readv); IMP(writev); IMP(getentropy); IMP(ioctl);
IMP(__error);
extern time_t mktime(struct tm *);
extern struct tm *localtime(const time_t *);
IMP(time); IMP(localtime_r); IMP(tzset); IMP(mktime); IMP(strftime);
IMP(localtime); IMP(gmtime); IMP(gmtime_r); IMP(difftime);

#define malloc malloc_imp
#define calloc calloc_imp
#define realloc realloc_imp
#define free free_imp
#define printf printf_imp
#define snprintf snprintf_imp
#define fopen fopen_imp
#define fwrite fwrite_imp
#define fread fread_imp
#define fseek fseek_imp
#define fseeko fseeko_imp
#define ftell ftell_imp
#define ftello ftello_imp
#define fclose fclose_imp
#define qsort qsort_imp
#define bsearch bsearch_imp
#define strtol strtol_imp
#define strtoul strtoul_imp
#define strtoll strtoll_imp
#define strtod strtod_imp
#define setjmp setjmp_imp
#define longjmp longjmp_imp
#define getenv getenv_imp
#define isatty isatty_imp
#define atexit atexit_imp
#define strcmp strcmp_imp
#define strlen strlen_imp
#define memcmp memcmp_imp
#define memset memset_imp
#define memcpy memcpy_imp
#define open open_imp
#define close close_imp
#define lseek lseek_imp
#define unlink unlink_imp
#define write write_imp
#define mkdir mkdir_imp
#define rmdir rmdir_imp
#define rename rename_imp
#define readlink readlink_imp
#define ftruncate ftruncate_imp
#define umask umask_imp
#define issetugid issetugid_imp
#define readv readv_imp
#define writev writev_imp
#define getentropy getentropy_imp
#define ioctl ioctl_imp
#define __error __error_imp
#define time time_imp
#define localtime_r localtime_r_imp
#define tzset tzset_imp
#define mktime mktime_imp
#define strftime strftime_imp
#define localtime localtime_imp
#define gmtime gmtime_imp
#define gmtime_r gmtime_r_imp
#define difftime difftime_imp
#define ERRNO (*__error())
#else
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <termios.h>
#define ls_iovec iovec
#define TIOCGETA_REQ TIOCGETA
#define ERRNO errno
#endif

static void at1(void) { printf("atexit=1\n"); }
static void at2(void) { printf("atexit=2\n"); }

static int cmp_int(const void *a, const void *b)
{
	int x = *(const int *)a, y = *(const int *)b;
	return (x > y) - (x < y);
}

static __attribute__((noinline)) void do_longjmp(jmp_buf env, int val)
{
#if defined(__ppc__) || defined(__powerpc__)
	__asm__ __volatile__("" ::: "r14", "r15", "r16", "r17", "r18", "r19", "r20", "r21", "r22", "r23", "r24", "r25", "r26", "r27", "r28", "r29", "r30");
#endif
	longjmp(env, val);
}

static __attribute__((noinline)) int check_setjmp_zero_and_regs(void)
{
	jmp_buf env;
	volatile int step = 0;
	int ok = 1;
#if defined(__ppc__) || defined(__powerpc__)
	/* Pin r14 across setjmp/longjmp explicitly so dropping r14 in setjmp_ppc.s fails loudly. */
	register unsigned int r14_saved __asm__("r14");
	unsigned int orig_r14 = r14_saved;
	r14_saved = 0x13572468u;
	__asm__ __volatile__("" : "+r"(r14_saved));
	int r = setjmp(env);
	if (r == 0) {
		step = 1;
		__asm__ __volatile__("lis r14, 0xdead\n\tori r14, r14, 0xbeef" ::: "r14");
		do_longjmp(env, 0);
	}
	unsigned int got_r14;
	__asm__ __volatile__("mr %0, r14" : "=r"(got_r14));
	r14_saved = orig_r14;
	__asm__ __volatile__("" : "+r"(r14_saved));
	if (r != 1 || step != 1 || got_r14 != 0x13572468u) ok = 0;
#else
	int r = setjmp(env);
	if (r == 0) {
		step = 1;
		do_longjmp(env, 0);
	}
	if (r != 1 || step != 1) ok = 0;
#endif
	volatile int r2_val = 0;
	int r2 = setjmp(env);
	if (r2 == 0) {
		r2_val = 99;
		do_longjmp(env, 42);
	}
	if (r2 != 42 || r2_val != 99) ok = 0;
	return ok;
}

static __attribute__((noinline)) int check_setjmp_fp(void)
{
	jmp_buf env;
	volatile double d = 3.141592653589793;
#if defined(__ppc__) || defined(__powerpc__)
	register double f20 __asm__("f20") = 1234.56789;
	__asm__ __volatile__("" : "+d"(f20));
	int r = setjmp(env);
	if (r == 0) {
		__asm__ __volatile__("fneg f20, f20" ::: "f20");
		do_longjmp(env, 7);
	}
	double got;
	__asm__ __volatile__("fmr %0, f20" : "=d"(got));
	return r == 7 && got == 1234.56789 && d == 3.141592653589793;
#else
	int r = setjmp(env);
	if (r == 0) do_longjmp(env, 7);
	return r == 7 && d == 3.141592653589793;
#endif
}

static int run_tty(const char *path)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0) { printf("tty_open_err=%d\n", ERRNO); return 1; }
	printf("tty_isatty=%d\n", isatty(fd));
#if defined(__ppc__) || defined(__powerpc__)
	struct guest_termios t;
	memset(&t, 0xaa, sizeof t);
#else
	struct termios t;
	memset(&t, 0xaa, sizeof t);
#endif
	if (ioctl(fd, TIOCGETA_REQ, &t) != 0) {
		printf("tty_ioctl_err=%d\n", ERRNO);
		close(fd);
		return 1;
	}
	printf("tty_iflag=%u\n", (unsigned int)t.c_iflag);
	printf("tty_oflag=%u\n", (unsigned int)t.c_oflag);
	printf("tty_cflag=%u\n", (unsigned int)t.c_cflag);
	printf("tty_lflag=%u\n", (unsigned int)t.c_lflag);
	printf("tty_cc=");
	for (int i = 0; i < 20; i++) printf("%02x", (unsigned int)t.c_cc[i]);
	printf("\n");
	printf("tty_ispeed=%u\n", (unsigned int)t.c_ispeed);
	printf("tty_ospeed=%u\n", (unsigned int)t.c_ospeed);
	close(fd);
	return 0;
}

static void print_tm(const char *what, const struct tm *tm)
{
	if (!tm) { printf("  %s=NULL\n", what); return; }
	printf("  %s=%d-%d-%d %d:%d:%d wday=%d yday=%d isdst=%d off=%ld zone=%s\n", what, tm->tm_year, tm->tm_mon, tm->tm_mday,
		tm->tm_hour, tm->tm_min, tm->tm_sec, tm->tm_wday, tm->tm_yday, tm->tm_isdst, (long)tm->tm_gmtoff, tm->tm_zone);
}

/* All of one zone: the caller picks it with TZ. Values fit a 32-bit time_t, as the ppc one is. */
static int run_tz(void)
{
	static const long times[] = {
		0, -1, -1000000000L, -2147483647L - 1, 2147483647L,
		1736942400L, 1752580800L,                 /* January and July 2025 */
		1743296399L, 1743296400L, 1761440399L, 1761440400L, /* Europe/Berlin */
		1741503599L, 1741503600L, 1762063199L, 1762063200L, /* America/New_York */
		1743865199L, 1743865200L, 1759591799L, 1759591800L, /* Australia/Lord_Howe */
		951782400L, 1709164800L, 1709251199L,     /* leap days of 2000 and 2024 */
		-2147483647L, 2147483646L,
	};
	printf("tzname_initial=[%s][%s]\n", tzname[0], tzname[1]);
	for (unsigned i = 0; i < sizeof times / sizeof times[0]; i++) {
		time_t t = (time_t)times[i];
		struct tm tm;
		memset(&tm, 0xaa, sizeof tm);
		struct tm *r = localtime_r(&t, &tm);
		if (r != &tm) { printf("t=%ld localtime_r failed\n", times[i]); continue; }
		printf("t=%ld %d-%d-%d %d:%d:%d wday=%d yday=%d isdst=%d off=%ld zone=%s\n", times[i], tm.tm_year, tm.tm_mon, tm.tm_mday,
			tm.tm_hour, tm.tm_min, tm.tm_sec, tm.tm_wday, tm.tm_yday, tm.tm_isdst, (long)tm.tm_gmtoff, tm.tm_zone);
		char s[128];
		size_t n = strftime(s, sizeof s, "%Y-%m-%d %H:%M:%S %z %Z %s %a %b %j %V", &tm);
		struct tm copy;
		memcpy(&copy, &tm, sizeof copy); /* a struct assignment would call memcpy directly, which ppc cannot bind */
		printf("  strftime=%u,%s mktime=%ld\n", (unsigned)n, n ? s : "", (long)mktime(&copy));
		print_tm("localtime", localtime(&t));
		print_tm("gmtime", gmtime(&t));
		const struct tm *held = localtime(&t), *held_utc = gmtime(&t); /* both before either is read: they are two buffers */
		print_tm("held localtime", held);
		print_tm("held gmtime", held_utc);
		struct tm utc;
		memset(&utc, 0xaa, sizeof utc);
		struct tm *g = gmtime_r(&t, &utc);
		print_tm("gmtime_r", g == &utc ? g : 0);
	}
	static const long pairs[][2] = { { 0, 100 }, { 100, 0 }, { 1, -1 }, { -5, -3 },
		{ -2147483647L - 1, 2147483647L }, { 2147483647L, -2147483647L - 1 } };
	for (unsigned i = 0; i < sizeof pairs / sizeof pairs[0]; i++)
		printf("difftime(%ld,%ld)=%.1f\n", pairs[i][0], pairs[i][1], difftime((time_t)pairs[i][0], (time_t)pairs[i][1]));
	tzset();
	printf("tzname=[%s][%s] timezone=%ld\n", tzname[0], tzname[1], (long)timezone);
	time_t stored = (time_t)-12345;
	time_t now = time(&stored), plain = time(0);
	printf("time_stored=%d time_null=%d\n", stored == now, plain >= now && plain - now < 5);
	/* the clock differs from run to run, so it goes to stderr for the script to judge */
	char line[96];
	int len = snprintf(line, sizeof line, "now=%ld stored=%ld\n", (long)now, (long)stored);
	write(2, line, (size_t)len);
	return 0;
}

static int run_main(const char *dir, const char *sympath)
{
	/* 1. malloc/calloc/realloc/free + 16B alignment + overflow ENOMEM */
	static const size_t sizes[] = { 0, 1, 7, 15, 16, 17, 63, 128, 129, 256, 4096, 131072, 200000 };
	int align_ok = 1;
	for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
		unsigned char *p = malloc(sizes[i]);
		if (!p || ((uintptr_t)p & 15u) != 0) { align_ok = 0; break; }
		if (sizes[i]) { p[0] = 0x5a; p[sizes[i] - 1] = 0xa5; }
		if (sizes[i] == 129) {
			unsigned char *q = realloc(p, 512);
			if (!q || ((uintptr_t)q & 15u) != 0 || q[0] != 0x5a || q[128] != 0xa5) { align_ok = 0; break; }
			p = q;
		}
		free(p);
	}
	free(0);
	unsigned char *z = calloc(32, 8);
	int z_ok = z != 0 && ((uintptr_t)z & 15u) == 0;
	for (int i = 0; z_ok && i < 256; i++) if (z[i] != 0) z_ok = 0;
	free(z);
	ERRNO = 0;
	volatile size_t ov_n = (size_t)-1 / 2 + 2, ov_m = 2;
	void *volatile ov = calloc(ov_n, ov_m);
	int ov_ok = (ov == 0 && ERRNO == ENOMEM);
#if defined(__ppc__) || defined(__powerpc__)
	ERRNO = 0;
	volatile size_t cap_n = ((size_t)1 << 30) + 1;
	void *volatile cap = malloc(cap_n);
	if (cap != 0 || ERRNO != ENOMEM) ov_ok = 0;
#endif
	printf("malloc_align=%d calloc_zero=%d malloc_ov=%d\n", align_ok, z_ok, ov_ok);

	/* 2. printf / snprintf */
	char fmt[160];
	snprintf(fmt, sizeof fmt, "d=%d u=%u lld=%lld x=%#x p=%p s=[%.4s] f=%.4f g=%.3g",
		-42, 3000000000u, -9000000000LL, 0x2a, (void *)0, "abcdef", 3.14159, 0.00456);
	printf("fmt=%s\n", fmt);
	printf("nan=%f inf=%f ninf=%f\n", 0.0 / 0.0, 1.0 / 0.0, -1.0 / 0.0);

	/* 3. qsort / bsearch */
	int arr[] = { 42, -7, 19, 0, 100, -100, 7, 19 };
	int n = (int)(sizeof arr / sizeof arr[0]);
	qsort(arr, (size_t)n, sizeof arr[0], cmp_int);
	printf("qsort=");
	for (int i = 0; i < n; i++) printf("%s%d", i ? "," : "", arr[i]);
	printf("\n");
	int key1 = 19, key2 = 55;
	int *f1 = bsearch(&key1, arr, (size_t)n, sizeof arr[0], cmp_int);
	int *f2 = bsearch(&key2, arr, (size_t)n, sizeof arr[0], cmp_int);
	printf("bsearch=%d,%d\n", f1 ? *f1 : -1, f2 ? 1 : 0);

	/* 4. strtol / strtoul / strtoll / strtod */
	char *end = 0, *dend = 0;
	long l1 = strtol("  -0x1f!", &end, 0);
	unsigned long u1 = strtoul("4000000000", 0, 10);
	long long ll1 = strtoll("-1234567890123", 0, 10);
	double d1 = strtod("12.75e-2", &dend);
	ERRNO = 0;
	(void)strtol("99999999999999999999999999", 0, 10);
	int er = ERRNO;
	printf("strto=%ld,%lu,%lld,%.5f,end=%c,dend0=%d,er=%d\n",
		l1, u1, ll1, d1, end ? *end : '?', dend && *dend == '\0', er);

	/* 5. setjmp / longjmp */
	printf("setjmp_int=%d setjmp_fp=%d\n", check_setjmp_zero_and_regs(), check_setjmp_fp());

	/* 6. getenv / isatty / issetugid */
	const char *ev = getenv("PPC_LIBC_ENV_PROBE");
	printf("env=%s isatty_stdout=%d issetugid=%d\n", ev ? ev : "MISSING", isatty(1), issetugid());

	/* 7. getentropy (32, 256, 257) */
	unsigned char ebuf[257];
	memset(ebuf, 0, sizeof ebuf);
	int g32 = getentropy(ebuf, 32);
	int nz32 = 0;
	for (int i = 0; i < 32; i++) nz32 |= ebuf[i];
	memset(ebuf, 0, sizeof ebuf);
	int g256 = getentropy(ebuf, 256);
	int nz256 = 0;
	for (int i = 0; i < 256; i++) nz256 |= ebuf[i];
	ERRNO = 0;
	int g257 = getentropy(ebuf, 257);
	int e257 = ERRNO;
	printf("entropy=%d,%d,%d,%d,%d,%d\n", g32, nz32 != 0, g256, nz256 != 0, g257, e257);

	/* 8. mkdir / rmdir / rename / readlink / ftruncate (> 4 GiB) / umask */
	char sub[512], f1p[512], f2p[512];
	snprintf(sub, sizeof sub, "%s/sub", dir);
	snprintf(f1p, sizeof f1p, "%s/a.bin", dir);
	snprintf(f2p, sizeof f2p, "%s/b.bin", dir);
	unsigned int old_um = umask(0077);
	unsigned int cur_um = umask(old_um);
	int mk = mkdir(sub, 0755);
	int rm = rmdir(sub);
	printf("umask_rt=%o mkdir=%d rmdir=%d\n", cur_um, mk, rm);

	FILE *fp = fopen(f1p, "w+b");
	if (!fp) { printf("fopen_err=%d\n", ERRNO); return 1; }
	const char msg[] = "stdio-file-payload";
	size_t nw = fwrite(msg, 1, sizeof msg - 1, fp);
	int sk = fseeko(fp, 0, SEEK_SET);
	off_t pos0 = ftello(fp);
	char rbuf[64];
	memset(rbuf, 0, sizeof rbuf);
	size_t nr = fread(rbuf, 1, sizeof msg - 1, fp);
	int sk_end = fseek(fp, 0, SEEK_END);
	long sz_end = ftell(fp);
	int cl = fclose(fp);
	printf("stdio=%u,%d,%lld,%u,%s,%d,%ld,%d\n",
		(unsigned int)nw, sk, (long long)pos0, (unsigned int)nr, rbuf, sk_end, sz_end, cl);

	int rn = rename(f1p, f2p);
	int tfd = open(f2p, O_RDWR);
	int ft = ftruncate(tfd, 0x100000005LL);
	long long fsz = (long long)lseek(tfd, 0, SEEK_END);
	close(tfd);
	unlink(f2p);
	printf("rename=%d ftrunc=%d fsz=%lld\n", rn, ft, fsz);

	char lbuf[128];
	memset(lbuf, 0, sizeof lbuf);
	long lr = readlink(sympath, lbuf, sizeof lbuf - 1);
	printf("readlink=%ld,%s\n", lr, lr > 0 ? lbuf : "ERR");

	/* 9. readv / writev */
	char vp[512];
	snprintf(vp, sizeof vp, "%s/iov.bin", dir);
	int vfd = open(vp, O_RDWR | O_CREAT | O_TRUNC, 0600);
	char w1[] = "hello-", w2[] = "scatter-", w3[] = "gather!";
	struct ls_iovec wv[3] = { { w1, 6 }, { w2, 8 }, { w3, 7 } };
	long wn = writev(vfd, wv, 3);
	lseek(vfd, 0, SEEK_SET);
	char r1[7] = { 0 }, r2[9] = { 0 }, r3[8] = { 0 };
	struct ls_iovec rv[3] = { { r1, 6 }, { r2, 8 }, { r3, 7 } };
	long rnv = readv(vfd, rv, 3);
	ERRNO = 0;
	long inv0 = writev(vfd, wv, 0);
	int e_inv0 = ERRNO;
	struct ls_iovec bad_len = { w1, 0x80000001ul };
	ERRNO = 0;
	long inv_big = writev(vfd, &bad_len, 1);
	int e_inv_big = ERRNO;
	close(vfd);
	unlink(vp);
	printf("iov=%ld,%ld,%s%s%s,inv0=%ld/%d,big=%ld/%d\n",
		wn, rnv, r1, r2, r3, inv0, e_inv0, inv_big, e_inv_big);

	/* 10. atexit LIFO + implicit stdio flush on return from main */
	atexit(at1);
	atexit(at2);
	printf("main_done=1\n");
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 2 && strcmp(argv[1], "tz") == 0) return run_tz();
	if (argc == 3 && strcmp(argv[1], "tty") == 0) return run_tty(argv[2]);
	if (argc == 4 && strcmp(argv[1], "main") == 0) return run_main(argv[2], argv[3]);
	return 2;
}
