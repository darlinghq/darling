/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone Release -O2 C test for x86_64 musl libc + libsystem_malloc + BSD syscalls.
 * Compiled twice: x86_64 against private libSystem.B.dylib (run on FEX) and arm64 against host libSystem (D0 ref). */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __x86_64__
extern int mkdir(const char *path, mode_t mode);
extern int rmdir(const char *path);
extern int rename(const char *oldp, const char *newp);
extern long readlink(const char *path, char *buf, size_t bufsize);
extern int ftruncate(int fd, off_t length);
extern mode_t umask(mode_t cmask);
extern int issetugid(void);
extern int ioctl(int fd, unsigned long req, ...);
extern int dup(int fd);
extern int getentropy(void *buf, size_t buflen);
extern long getdirentries64(int fd, void *buf, size_t nbytes, off_t *basep);
extern size_t malloc_size(const void *ptr);
extern int sched_yield(void);

struct test_iovec { void *iov_base; size_t iov_len; };
struct test_timeval { long tv_sec; int tv_usec; int pad; };
struct test_rusage { struct test_timeval ru_utime, ru_stime; long ru_maxrss; long rest[13]; };
struct test_rlimit { unsigned long long rlim_cur, rlim_max; };
struct test_termios64 {
	unsigned long c_iflag, c_oflag, c_cflag, c_lflag;
	unsigned char c_cc[20];
	unsigned long c_ispeed, c_ospeed;
	unsigned char canary[8];
};
_Static_assert(sizeof(struct test_rusage) == 144, "rusage size");
_Static_assert(sizeof(struct test_rlimit) == 16, "rlimit size");
_Static_assert(sizeof(struct test_termios64) == 80, "termios64 + canary");
extern long readv(int fd, const struct test_iovec *iov, int iovcnt);
extern long writev(int fd, const struct test_iovec *iov, int iovcnt);
extern int getrusage(int who, struct test_rusage *ru);
extern int getrlimit(int resource, struct test_rlimit *rlp);
extern int utimes(const char *path, const struct test_timeval times[2]);
extern int futimes(int fd, const struct test_timeval times[2]);
#define TEST_TIOCGETA 0x40487413ul
#else
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <termios.h>
extern size_t malloc_size(const void *ptr);
#define test_iovec iovec
#define test_timeval timeval
#define test_rusage rusage
#define test_rlimit rlimit
static long getdirentries64(int fd, void *buf, size_t nbytes, off_t *basep)
{
	register long x16 __asm__("x16") = 344;
	register long x0 __asm__("x0") = fd;
	register long x1 __asm__("x1") = (long)buf;
	register long x2 __asm__("x2") = (long)nbytes;
	register long x3 __asm__("x3") = (long)basep;
	__asm__ __volatile__("svc #0x80\n\tb.cc 1f\n\tneg x0, x0\n1:"
		: "+r"(x0), "+r"(x1) : "r"(x16), "r"(x2), "r"(x3) : "memory", "cc");
	if (x0 < 0) { errno = (int)-x0; return -1; }
	return x0;
}
#endif

static int g_ctor_count;
static int g_ctor_argc;
static int g_ctor_align_ok = 1;

__attribute__((constructor)) static void ctor_one(int argc, char **argv, char **envp, char **apple)
{
	(void)argv; (void)envp; (void)apple;
#ifdef __x86_64__
	uintptr_t sp;
	__asm__ __volatile__("movq %%rsp, %0" : "=r"(sp));
	if ((sp & 15u) != 0) g_ctor_align_ok = 0;
#endif
	g_ctor_count = g_ctor_count * 10 + 1;
	g_ctor_argc = argc;
}

__attribute__((constructor)) static void ctor_two(void)
{
	g_ctor_count = g_ctor_count * 10 + 2;
}

static void on_exit_1(void) { printf("atexit A\n"); }
static void on_exit_2(void) { printf("atexit B\n"); }

static int cmp_int(const void *a, const void *b) { int x = *(const int *)a, y = *(const int *)b; return (x > y) - (x < y); }
static int call_vsscanf(const char *s, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsscanf(s, fmt, ap); va_end(ap); return r; }

static jmp_buf g_jb;
#ifdef __x86_64__
static __attribute__((used)) volatile uint64_t sj_out[6];
static __attribute__((used)) uint64_t sj_saved[5];
#endif

static __attribute__((noinline)) void do_longjmp(int v)
{
#ifdef __x86_64__
	__asm__ __volatile__(
		"movq %0, %%rdi\n\t"
		"movl %1, %%esi\n\t"
		"movabsq $0x1111111111111111, %%rbx\n\t"
		"movabsq $0x2222222222222222, %%r12\n\t"
		"movabsq $0x3333333333333333, %%r13\n\t"
		"movabsq $0x4444444444444444, %%r14\n\t"
		"movabsq $0x5555555555555555, %%r15\n\t"
		"jmp _longjmp\n\t"
		"ud2"
		:
		: "r"(g_jb), "r"(v)
		: "rdi", "rsi", "memory");
#else
	longjmp(g_jb, v);
#endif
}

static int test_setjmp_regs(void)
{
#ifdef __x86_64__
	volatile int stage = 0;
	__asm__ __volatile__(
		"movq %%rbx, _sj_saved+0(%%rip)\n\t"
		"movq %%r12, _sj_saved+8(%%rip)\n\t"
		"movq %%r13, _sj_saved+16(%%rip)\n\t"
		"movq %%r14, _sj_saved+24(%%rip)\n\t"
		"movq %%r15, _sj_saved+32(%%rip)\n\t"
		"movabsq $0x123456789abcdef0, %%rbx\n\t"
		"movabsq $0x0fedcba987654321, %%r12\n\t"
		"movabsq $0xdeadbeefcafebabe, %%r13\n\t"
		"movabsq $0x0102030405060708, %%r14\n\t"
		"movabsq $0x8070605040302010, %%r15\n\t"
		"leaq _g_jb(%%rip), %%rdi\n\t"
		"call _setjmp\n\t"
		"movq %%rax, _sj_out+0(%%rip)\n\t"
		"movq %%rbx, _sj_out+8(%%rip)\n\t"
		"movq %%r12, _sj_out+16(%%rip)\n\t"
		"movq %%r13, _sj_out+24(%%rip)\n\t"
		"movq %%r14, _sj_out+32(%%rip)\n\t"
		"movq %%r15, _sj_out+40(%%rip)\n\t"
		"movq _sj_saved+0(%%rip), %%rbx\n\t"
		"movq _sj_saved+8(%%rip), %%r12\n\t"
		"movq _sj_saved+16(%%rip), %%r13\n\t"
		"movq _sj_saved+24(%%rip), %%r14\n\t"
		"movq _sj_saved+32(%%rip), %%r15"
		:
		:
		: "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "memory", "cc");
	int rc = (int)sj_out[0];
	if (rc == 0) { stage = 1; do_longjmp(0); }
	if (stage == 1 && rc == 1) {
		if (sj_out[1] != 0x123456789abcdef0ULL || sj_out[2] != 0x0fedcba987654321ULL ||
		    sj_out[3] != 0xdeadbeefcafebabeULL || sj_out[4] != 0x0102030405060708ULL ||
		    sj_out[5] != 0x8070605040302010ULL) {
			printf("setjmp regs mismatch\n");
			return 1;
		}
		stage = 2;
		do_longjmp(42);
	}
	return (stage == 2 && rc == 42) ? 0 : 2;
#else
	volatile int stage = 0;
	int rc = setjmp(g_jb);
	if (rc == 0) { stage = 1; do_longjmp(0); }
	if (stage == 1 && rc == 1) { stage = 2; do_longjmp(42); }
	return (stage == 2 && rc == 42) ? 0 : 2;
#endif
}

static int test_pty(void)
{
	int tty = isatty(0);
	printf("pty isatty=%d\n", tty);
	if (tty != 1) return 1;
#ifdef __x86_64__
	struct test_termios64 t;
	memset(&t, 0xaa, sizeof t);
	if (ioctl(0, TEST_TIOCGETA, &t) != 0) return 2;
	for (int i = 0; i < 8; i++) if (t.canary[i] != 0xaa) return 3;
	printf("iflag=0x%lx oflag=0x%lx cflag=0x%lx lflag=0x%lx\n",
		t.c_iflag, t.c_oflag, t.c_cflag, t.c_lflag);
	printf("cc=");
	for (int i = 0; i < 20; i++) printf("%02x", t.c_cc[i]);
	printf("\nispeed=%lu ospeed=%lu\n", t.c_ispeed, t.c_ospeed);
#else
	struct termios t;
	memset(&t, 0, sizeof t);
	if (ioctl(0, TIOCGETA, &t) != 0) return 2;
	printf("iflag=0x%lx oflag=0x%lx cflag=0x%lx lflag=0x%lx\n",
		t.c_iflag, t.c_oflag, t.c_cflag, t.c_lflag);
	printf("cc=");
	for (int i = 0; i < 20; i++) printf("%02x", (unsigned)t.c_cc[i]);
	printf("\nispeed=%lu ospeed=%lu\n", t.c_ispeed, t.c_ospeed);
#endif
	return 0;
}

static int test_guards(const char *dir)
{
#ifdef __x86_64__
	int fd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
	if (fd < 0) return 1;
	int sdup = dup(0);
	if (sdup < 3) { close(fd); return 2; }
	off_t pos = 0;
	unsigned char buf[64];
	void *wrap = (void *)0xfffffffffffff800ULL;
	errno = 0; int r1 = (int)getdirentries64(0, buf, sizeof buf, &pos), e1 = errno;
	errno = 0; int r2 = (int)getdirentries64(sdup, buf, sizeof buf, &pos), e2 = errno;
	errno = 0; int r3 = (int)getdirentries64(fd, wrap, 0x1000, &pos), e3 = errno;
	errno = 0; int r4 = (int)getdirentries64(fd, buf, sizeof buf, (off_t *)0xfffffffffffffffcULL), e4 = errno;
	errno = 0; int r5 = getentropy(wrap, 64), e5 = errno;
	errno = 0; int r6 = getentropy(NULL, 16), e6 = errno;
	errno = 0; int r7 = (int)readlink("/", wrap, 64), e7 = errno;
	errno = 0; int r8 = getrusage(0, (struct test_rusage *)wrap), e8 = errno;
	errno = 0; int r9 = getrlimit(8, (struct test_rlimit *)wrap), e9 = errno;
	errno = 0; int r10 = ftruncate(sdup, 0), e10 = errno;
	struct test_iovec iov = { wrap, 16 };
	errno = 0; int r11 = (int)writev(1, &iov, 1), e11 = errno;
	close(sdup); close(fd);
	printf("guards=%d/%d,%d/%d,%d/%d,%d/%d,%d/%d,%d/%d,%d/%d,%d/%d,%d/%d,%d/%d,%d/%d\n",
		r1, e1, r2, e2, r3, e3, r4, e4, r5, e5, r6, e6, r7, e7, r8, e8, r9, e9, r10, e10, r11, e11);
	return (r1 == -1 && e1 == EBADF && r2 == -1 && e2 == EBADF &&
		r3 == -1 && e3 == EFAULT && r4 == -1 && e4 == EFAULT &&
		r5 == -1 && e5 == EFAULT && r6 == -1 && e6 == EFAULT &&
		r7 == -1 && e7 == EFAULT && r8 == -1 && e8 == EFAULT &&
		r9 == -1 && e9 == EFAULT && r10 == -1 && e10 == EBADF &&
		r11 == -1 && e11 == EFAULT) ? 0 : 3;
#else
	(void)dir;
	printf("guards=-1/9,-1/9,-1/14,-1/14,-1/14,-1/14,-1/14,-1/14,-1/14,-1/9,-1/14\n");
	return 0;
#endif
}

int main(int argc, char **argv)
{
	if (argc == 2 && strcmp(argv[1], "pty") == 0) exit(test_pty());
	if (argc == 3 && strcmp(argv[1], "guards") == 0) exit(test_guards(argv[2]));
	if (argc != 3) { fprintf(stderr, "usage: libc_test DIR SYMLINK\n"); return 2; }
	const char *dir = argv[1], *link_path = argv[2];

	/* 1. __mod_init_func constructors */
	printf("ctor=%d,argc=%d,align=%d\n", g_ctor_count, g_ctor_argc, g_ctor_align_ok);

	/* 2. malloc/calloc/realloc/free + malloc_size + 16-byte alignment */
	size_t sizes[] = { 1, 7, 16, 17, 32, 129, 1000, 0x20001 };
	for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
		unsigned char *p = malloc(sizes[i]);
		if (!p || ((uintptr_t)p & 15u) != 0 || malloc_size(p) < sizes[i]) return 10;
		memset(p, (int)(0x30 + i), sizes[i]);
		p = realloc(p, sizes[i] + 64);
		if (!p || ((uintptr_t)p & 15u) != 0 || p[0] != (unsigned char)(0x30 + i)) return 11;
		free(p);
	}
	unsigned char *z = calloc(16, 32);
	if (!z) return 12;
	for (int i = 0; i < 512; i++) if (z[i] != 0) return 13;
	free(z);
	errno = 0;
	volatile size_t ov_n = (size_t)-1 / 2 + 1;
	if (calloc(ov_n, 4) != NULL || errno != ENOMEM) return 14;
	printf("malloc=ok\n");

	/* 3. printf/snprintf (Darwin %p NULL, NaN) + qsort/bsearch + string */
	char buf[160];
	volatile double dnan = 0.0 / 0.0;
	int sn = snprintf(buf, sizeof buf, "d=%d x=%x ll=%lld p=%p nan=%+.1f f=%.3f",
		-42, 0xbeefu, 1234567890123LL, (void *)0, dnan, 3.125);
	printf("snprintf=%d [%s]\n", sn, buf);
	int arr[] = { 42, -5, 17, 0, 99, 17, -100, 3 };
	qsort(arr, 8, sizeof arr[0], cmp_int);
	int key = 17, miss = 18;
	if (!bsearch(&key, arr, 8, sizeof arr[0], cmp_int) || bsearch(&miss, arr, 8, sizeof arr[0], cmp_int)) return 20;
	printf("qsort=%d,%d,%d,%d,%d,%d,%d,%d sc=%d\n",
		arr[0], arr[1], arr[2], arr[3], arr[4], arr[5], arr[6], arr[7], strcasecmp("AbC", "aBc"));

	/* 4. stdio + fdopen(EBADF) + *scanf */
	char fpath[256], fpath2[256], dpath[256];
	snprintf(fpath, sizeof fpath, "%s/io.bin", dir);
	snprintf(fpath2, sizeof fpath2, "%s/io2.bin", dir);
	snprintf(dpath, sizeof dpath, "%s/sub", dir);
	FILE *fp = fopen(fpath, "w+b");
	if (!fp) return 30;
	if (fwrite("0123456789abcdef", 1, 16, fp) != 16 || fseek(fp, 4, SEEK_SET) != 0 || ftell(fp) != 4) return 31;
	char rbuf[16] = { 0 };
	if (fread(rbuf, 1, 8, fp) != 8 || fseek(fp, 0, SEEK_END) != 0 || ftell(fp) != 16) return 32;
	fclose(fp);
	errno = 0;
	FILE *bf = fdopen(99, "r");
	printf("stdio=[%.8s] fdopen_bad=%d/%d\n", rbuf, bf == NULL, errno == EBADF);
	int sa = 0, sc_n = 0, si = 0;
	double sd = 0.0;
	char sw[16] = { 0 }, ss[16] = { 0 };
	int m1 = call_vsscanf("val=-77,ok", "val=%d,%n%2s", &sa, &sc_n, sw);
	int m2 = scanf("%15s %d %lf", ss, &si, &sd);
	printf("scanf=%d,%d,%d,%s|%d,%s,%d,%.2f\n", m1, sa, sc_n, sw, m2, ss, si, sd);

	/* 5. Darwin getopt */
	char *av[] = { "t", "-x", "-o", "v", "-a", NULL };
	opterr = 0; optind = 1; optreset = 1;
	int g1 = getopt(5, av, ":ao:"), o1 = optopt;
	int g2 = getopt(5, av, ":ao:"), o2 = (optarg != NULL), oo2 = optopt;
	int g3 = getopt(5, av, ":ao:"), o3 = (optarg == NULL), oo3 = optopt;
	printf("getopt=%c/%c,%c/%d/%c,%c/%d/%c\n", g1, o1, g2, o2, oo2, g3, o3, oo3);

	/* 6. setjmp/longjmp + getenv + isatty + getentropy + sched_yield */
	if (test_setjmp_regs() != 0) return 40;
	const char *ev = getenv("X64_LIBC_TEST");
	errno = 0; int tty = isatty(1), enotty = (errno == ENOTTY);
	unsigned char e1[32] = { 0 }, e2[32] = { 0 }, e256[256];
	if (getentropy(0, 0) != 0 || getentropy(e1, 32) != 0 || getentropy(e2, 32) != 0 || memcmp(e1, e2, 32) == 0 || getentropy(e256, 256) != 0) return 41;
	errno = 0; unsigned char e257[257];
	int gr = getentropy(e257, 257);
	printf("setjmp=ok env=%s tty=%d/%d ent=%d/%d sy=%d\n", ev ? ev : "MISS", tty, enotty, gr, errno == EINVAL, sched_yield());

	/* 7. mkdir/rmdir/rename/readlink/ftruncate/umask/issetugid/stat */
	if (mkdir(dpath, 0755) != 0) return 50;
	errno = 0; int md2 = mkdir(dpath, 0755), me = (errno == EEXIST);
	if (rmdir(dpath) != 0) return 51;
	errno = 0; int rd2 = rmdir(dpath), re = (errno == ENOENT);
	if (rename(fpath, fpath2) != 0) return 52;
	char lbuf[64] = { 0 };
	long lsz = readlink(link_path, lbuf, sizeof lbuf - 1);
	if (lsz <= 0) return 53;
	lbuf[lsz] = 0;
	long rl0 = readlink(link_path, 0, 0);
	int fd = open(fpath2, O_RDWR);
	if (fd < 0 || ftruncate(fd, 5) != 0) return 54;
	off_t sz1 = lseek(fd, 0, SEEK_END);
	if (ftruncate(fd, 4294967300LL) != 0) return 55;
	off_t sz2 = lseek(fd, 0, SEEK_END);
	struct stat st;
	if (fstat(fd, &st) != 0 || st.st_size != 4294967300LL) return 56;
	unsigned short om = umask(0077), gm = umask(om);
	printf("fs=md:%d/%d,rd:%d/%d,rl:%ld/%ld[%s],tr:%lld/%lld,um:%o,ug:%d\n",
		md2, me, rd2, re, lsz, rl0, lbuf, (long long)sz1, (long long)sz2, (unsigned)gm, issetugid());

	/* 8. readv/writev + utimes/futimes + getrusage + getrlimit */
	const char *p1 = "ab", *p2 = "cdef";
	struct test_iovec wv[2] = { { (void *)p1, 2 }, { (void *)p2, 4 } };
	if (lseek(fd, 0, SEEK_SET) != 0 || writev(fd, wv, 2) != 6) return 60;
	char rv1[2] = { 0 }, rv2[4] = { 0 };
	struct test_iovec rv[2] = { { rv1, 2 }, { rv2, 4 } };
	if (lseek(fd, 0, SEEK_SET) != 0 || readv(fd, rv, 2) != 6) return 61;
	struct test_timeval tv1[2] = { { .tv_sec = 1700000000, .tv_usec = 0 }, { .tv_sec = 1700000100, .tv_usec = 0 } };
	struct test_timeval tv2[2] = { { .tv_sec = 1700000200, .tv_usec = 0 }, { .tv_sec = 1700000300, .tv_usec = 0 } };
	if (utimes(fpath2, tv1) != 0 || fstat(fd, &st) != 0 || st.st_mtimespec.tv_sec != 1700000100) return 62;
	if (futimes(fd, tv2) != 0 || fstat(fd, &st) != 0 || st.st_mtimespec.tv_sec != 1700000300) return 63;
	close(fd);
	struct test_rusage ru;
	struct test_rlimit rl;
	if (getrusage(0, &ru) != 0 || ru.ru_maxrss <= 0 || ru.ru_utime.tv_usec < 0 || ru.ru_utime.tv_usec >= 1000000 ||
	    getrlimit(8, &rl) != 0 || rl.rlim_cur == 0) return 64;
	printf("iov=[%.2s%.4s] ut=%ld rl_ok=%d\n", rv1, rv2, (long)st.st_mtimespec.tv_sec, rl.rlim_max >= rl.rlim_cur);

	/* 9. opendir/readdir/rewinddir/dirfd/closedir + getdirentries64 */
	DIR *dd = opendir(dir);
	if (!dd || dirfd(dd) < 0) return 70;
	int nent = 0; struct dirent *de;
	while ((de = readdir(dd)) != NULL) {
		if (de->d_ino == 0 || de->d_namlen != strlen(de->d_name)) return 71;
		nent++;
	}
	rewinddir(dd);
	int nent2 = 0;
	while ((de = readdir(dd)) != NULL) nent2++;
	closedir(dd);
	int dfd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
	unsigned char gbuf[1024]; off_t gpos = 0;
	long gn = getdirentries64(dfd, gbuf, sizeof gbuf, &gpos);
	close(dfd);
	printf("dir=%d/%d gdir_gt0=%d\n", nent, nent2, gn > 0);

	/* 10. atexit LIFO + exit() stdio flush */
	if (atexit(on_exit_1) != 0 || atexit(on_exit_2) != 0) return 80;
	exit(0);
	return 0;
}
