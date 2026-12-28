/* SPDX-License-Identifier: GPL-3.0-only */
/* Probe of libsystem_libcfn.sh: the libc functions objc4's clients need (directories, readlink, time, setlocale, sscanf, memset_pattern16),
 * run as a guest and as a host program (-DHOST); every `pub.` line must be identical. D:dir names a scratch tree the sh prepared. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <time.h>
#include <locale.h>
extern void _exit(int);

#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#define F_GETFD 1
#endif

static const char *dir;

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void list(const char *name, const char *sub, int verbose)
{
	char path[600];
	snprintf(path, sizeof path, "%s/%s", dir, sub);
	DIR *d = opendir(path);
	if (!d) { printf("pub.%s=open failed %d\n", name, errno); return; }
	static char *names[400];
	int n = 0;
	for (struct dirent *e = readdir(d); e && n < 400; e = readdir(d)) {
		char buf[1100];
		snprintf(buf, sizeof buf, "%s/%d", e->d_name, e->d_type);
		names[n++] = strdup(buf);
	}
	qsort(names, (size_t)n, sizeof names[0], cmp);
	printf("pub.%s=%d", name, n);
	unsigned long sum = 0;
	for (int i = 0; i < n; i++) {
		if (verbose) printf(",%s", names[i]);
		for (const char *c = names[i]; *c; c++) sum = sum * 31 + (unsigned char)*c;
		free(names[i]);
	}
	printf(",%lx\n", sum);
	printf("pub.%s_closedir=%d\n", name, closedir(d));
}

static void dirent_cases(void)
{
	list("readdir_small", "small", 1);
	list("readdir_big", "big", 0); /* 300 files: more than one getdirentries call */
	DIR *d;
	char path[600];
	snprintf(path, sizeof path, "%s/small", dir);
	d = opendir(path);
	while (readdir(d)) ;
	errno = 1234; /* the end of a directory is not an error: errno is left as it was, on every further call too */
	struct dirent *end1 = readdir(d), *end2 = readdir(d);
	printf("pub.readdir_eof_errno=%d,%d\n", end1 == 0 && end2 == 0, errno);
	closedir(d);
	int fd0 = open("/dev/null", O_RDONLY);
	close(fd0);
	snprintf(path, sizeof path, "%s/small", dir);
	d = opendir(path);
	closedir(d);
	int fd1 = open("/dev/null", O_RDONLY);
	printf("pub.closedir_frees_fd=%d\n", fd1 == fd0);
	close(fd1);
	d = opendir(path); /* takes the lowest free descriptor, which is the one just closed */
	printf("pub.opendir_cloexec=%d\n", (fcntl(fd0, F_GETFD) & FD_CLOEXEC) != 0);
	closedir(d);
	errno = 0; d = opendir("/nonexistent/dir");
	printf("pub.opendir_missing=%d,%d\n", d == 0, errno);
	snprintf(path, sizeof path, "%s/small/a", dir);
	errno = 0; d = opendir(path);
	printf("pub.opendir_file=%d,%d\n", d == 0, errno);
	char link[600], buf[64];
	snprintf(link, sizeof link, "%s/small/lnk", dir);
	long n = readlink(link, buf, sizeof buf);
	printf("pub.readlink=%ld,%.*s\n", n, n > 0 ? (int)n : 0, buf);
	memset(buf, 'x', sizeof buf);
	n = readlink(link, buf, 3);
	printf("pub.readlink_short=%ld,%.4s\n", n, buf); /* cut at 3 bytes, no terminator */
	errno = 0; n = readlink(path, buf, sizeof buf);
	printf("pub.readlink_notlink=%ld,%d\n", n, errno);
	errno = 0; n = readlink("/nonexistent/x", buf, sizeof buf);
	printf("pub.readlink_missing=%ld,%d\n", n, errno);
}

static int entries(const char *path)
{
	DIR *d = opendir(path);
	int n = 0;
	if (!d) return -1;
	while (readdir(d)) n++;
	closedir(d);
	return n;
}

/* Guest only, under launch --vchroot: V:path names a host directory outside the root, which the guest's opendir must not reach. */
static void vchroot_cases(const char *outside)
{
	DIR *d;
	printf("vc.inside=%d\n", entries("/vt") - 2);
	errno = 0; d = opendir(outside);
	printf("vc.outside=%d,%d\n", d == 0, errno);
	printf("vc.dotdot=%d\n", entries("/") > 0 && entries("/") == entries("/.."));
}

static void time_cases(void)
{
	time_t t = 0, r = time(&t);
	struct timeval { long s; int us; } tv;
	extern int gettimeofday(void *, void *);
	gettimeofday(&tv, 0);
	printf("pub.time=%s\n", r == t && r > 1700000000 && tv.s - r >= 0 && tv.s - r <= 1 && time(0) >= r ? "ok" : "bad");
}

static void locale_cases(void)
{
	const char *r;
	r = setlocale(LC_ALL, "C"); printf("pub.setlocale_c=%s\n", r ? r : "(null)");
	r = setlocale(LC_ALL, "POSIX"); printf("pub.setlocale_posix=%s\n", r ? r : "(null)");
	r = setlocale(LC_CTYPE, 0); printf("pub.setlocale_query=%s\n", r ? r : "(null)");
	r = setlocale(LC_ALL, "xx_YY"); printf("pub.setlocale_unknown=%s\n", r ? r : "(null)");
	r = setlocale(LC_ALL, 0); printf("pub.setlocale_unchanged=%s\n", r ? r : "(null)");
	r = setlocale(99, "C"); printf("pub.setlocale_bad_category=%s\n", r ? r : "(null)");
	r = setlocale(7, "C"); printf("pub.setlocale_category_7=%s\n", r ? r : "(null)");
	r = setlocale(LC_ALL, "C.UTF-8"); printf("div.setlocale_c_utf8=%s\n", r ? r : "(null)");
	r = setlocale(LC_NUMERIC, "C"); printf("pub.setlocale_back=%s\n", r ? r : "(null)");
}

static void pattern_cases(void)
{
	unsigned char p[16], b[64];
	for (int i = 0; i < 16; i++) p[i] = (unsigned char)(i + 1);
	memset(b, 0xee, sizeof b);
	memset_pattern16(b + 3, p, 37);
	printf("pub.pattern=");
	for (int i = 0; i < 48; i++) printf("%02x", b[i]);
	printf("\n");
	memset_pattern16(b, p, 0);
	memset_pattern16(b + 40, p, 16);
	printf("pub.pattern_whole=%d,%02x%02x\n", !memcmp(b + 40, p, 16), b[39], b[56]);
}

/* musl's sscanf does not backtrack over a partly matched number, Darwin's does: each of these prints a `div.` line the sh requires to
 * differ from the host's and to equal the value it pins (known-issues.md). */
static void scan_divergences(void)
{
	int a = -1, n = -1, r;
	double d = -1;
	long long ll = -1;
	char c[8];
	r = sscanf("0x", "%x%n", &a, &n); printf("div.scan_0x_hex=%d,%d,%d\n", r, a, n);
	a = -1; n = -1; d = -1; r = sscanf("1e", "%lf%n", &d, &n); printf("div.scan_1e=%d,%g,%d\n", r, d, n);
	n = -1; d = -1; r = sscanf("1e+x", "%lf%n", &d, &n); printf("div.scan_1e_plus_x=%d,%g,%d\n", r, d, n);
	n = -1; d = -1; r = sscanf("1.5e3", "%4lf%n", &d, &n); printf("div.scan_width4_float=%d,%g,%d\n", r, d, n);
	n = -1; r = sscanf("9223372036854775808", "%lld%n", &ll, &n); printf("div.scan_llong_overflow=%d,%lld,%d\n", r, ll, n);
	memset(c, '.', sizeof c); n = -1; r = sscanf("abc", "%5c%n", c, &n); printf("div.scan_5c_short=%d,%.3s,%d\n", r, c, n);
}

static void scan_cases(void)
{
	scan_divergences();
	int a = -1, b = -1, n = -1, r;
	char s[32] = "", t[32] = "";
	double d = -1, e = -1, f = -1;
	r = sscanf("12 abc 3.5", "%d %31s %lf", &a, s, &d); printf("pub.scan_mix=%d,%d,%s,%g\n", r, a, s, d);
	r = sscanf("ff 0x1F 077", "%x %i %o", &a, &b, &n); printf("pub.scan_bases=%d,%d,%d,%d\n", r, a, b, n);
	r = sscanf("abcdef", "%3c%n", s, &n); s[3] = 0; printf("pub.scan_width=%d,%s,%d\n", r, s, n);
	r = sscanf("hello world", "%31[a-z] %31[^\n]", s, t); printf("pub.scan_set=%d,%s,%s\n", r, s, t);
	a = -1; r = sscanf("7", "%d %d", &a, &b); printf("pub.scan_short=%d,%d\n", r, a);
	a = -1; r = sscanf("x", "%d", &a); printf("pub.scan_nomatch=%d,%d\n", r, a);
	r = sscanf("", "%d", &a); printf("pub.scan_eof=%d\n", r);
	signed char sc = 0; short sh = 0; r = sscanf("-5 +6", "%hhd %hd", &sc, &sh); printf("pub.scan_small=%d,%d,%d\n", r, sc, sh);
	r = sscanf("1e3 inf -nan", "%lf %lf %lf", &d, &e, &f); printf("pub.scan_float=%d,%g,%g,%d\n", r, d, e, f != f);
	char c1 = 0, c2 = 0; r = sscanf("a b", "%c %c", &c1, &c2); printf("pub.scan_chars=%d,%c,%c\n", r, c1, c2);
	long l = 0; r = sscanf("123456789012", "%ld", &l); printf("pub.scan_long=%d,%ld\n", r, l);
	a = 0; r = sscanf("12abc 5", "%d%*s %d", &a, &b); printf("pub.scan_skip=%d,%d,%d\n", r, a, b);
	r = sscanf("% 9", "%% %d", &a); printf("pub.scan_percent=%d,%d\n", r, a);
	float fl = 0; r = sscanf("3.25", "%f", &fl); printf("pub.scan_f=%d,%g\n", r, (double)fl);
}

int main(int argc, char **argv)
{
	for (int i = 1; i < argc; i++) if (argv[i][0] == 'V' && argv[i][1] == ':') { vchroot_cases(argv[i] + 2); fflush(stdout); _exit(0); }
	for (int i = 1; i < argc; i++) if (argv[i][0] == 'D' && argv[i][1] == ':') dir = argv[i] + 2;
	if (!dir) { printf("no D: argument\n"); return 2; }
	dirent_cases();
	time_cases();
	locale_cases();
	pattern_cases();
	scan_cases();
	fflush(stdout);
#ifndef HOST
	_exit(0);
#endif
	return 0;
}
