/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone Release -O2 C test for i386 musl libc + libsystem_malloc + BSD syscalls.
 * Compiled twice: i386 against private libSystem.B.dylib (run on FEX) and arm64 against host libSystem (D0 reference). */
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __i386__
extern int mkdir(const char *path, unsigned short mode);
extern int rmdir(const char *path);
extern int rename(const char *oldp, const char *newp);
extern long readlink(const char *path, char *buf, size_t bufsize);
extern int ftruncate(int fd, off_t length);
extern unsigned short umask(unsigned short cmask);
extern int issetugid(void);
extern int ioctl(int fd, unsigned long req, ...);

static int host_getentropy(void *buf, size_t len)
{
	int ret;
	__asm__ __volatile__(
		"pushl %2\n\t"
		"pushl %1\n\t"
		"pushl $0\n\t"
		"movl $500, %%eax\n\t"
		"int $0x80\n\t"
		"leal 12(%%esp), %%esp\n\t"
		"jae 1f\n\t"
		"movl %%eax, %0\n\t"
		"jmp 2f\n"
		"1:\txorl %0, %0\n"
		"2:"
		: "=r"(ret)
		: "r"(buf), "r"(len)
		: "eax", "ecx", "edx", "memory", "cc");
	if (ret != 0) {
		*__error() = ret;
		return -1;
	}
	return 0;
}

struct guest_termios32 {
	uint32_t c_iflag, c_oflag, c_cflag, c_lflag;
	uint8_t c_cc[20];
	uint32_t c_ispeed, c_ospeed;
	uint8_t canary[8];
};
#define TEST_TIOCGETA 0x402c7413ul
#else
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
static int host_getentropy(void *buf, size_t len) { return getentropy(buf, len); }
#endif

static void on_exit_1(void) { printf("atexit A\n"); }
static void on_exit_2(void) { printf("atexit B\n"); }

static int cmp_int(const void *a, const void *b)
{
	int x = *(const int *)a, y = *(const int *)b;
	return (x > y) - (x < y);
}

static jmp_buf g_jb;
#ifdef __i386__
static __attribute__((used)) volatile uint32_t sj_out[4];
static __attribute__((used)) uint32_t sj_saved[3];
#endif
static __attribute__((noinline)) void do_longjmp(int v)
{
#ifdef __i386__
	/* Clobber callee-saved registers right before longjmp so restoration is strictly tested. */
	__asm__ __volatile__(
		"pushl %0\n\t"
		"pushl %1\n\t"
		"movl $0x11111111, %%ebx\n\t"
		"movl $0x22222222, %%esi\n\t"
		"movl $0x33333333, %%edi\n\t"
		"call _longjmp\n\t"
		"ud2"
		:
		: "r"(v), "r"(g_jb)
		: "memory");
#else
	longjmp(g_jb, v);
#endif
}

static int test_setjmp_regs(void)
{
#ifdef __i386__
	volatile int stage = 0;
	/* Keep all saved state in static storage: nothing may sit below esp across a non-local jump. */
	__asm__ __volatile__(
		"call 1f\n"
		"1:\tpopl %%ecx\n\t"
		"movl %%ebx, (_sj_saved-1b)(%%ecx)\n\t"
		"movl %%esi, (_sj_saved+4-1b)(%%ecx)\n\t"
		"movl %%edi, (_sj_saved+8-1b)(%%ecx)\n\t"
		"leal (_g_jb-1b)(%%ecx), %%edx\n\t"
		"movl $0x12345678, %%ebx\n\t"
		"movl $0x9abcdef0, %%esi\n\t"
		"movl $0xdeadbeef, %%edi\n\t"
		"pushl %%edx\n\t"
		"call _setjmp\n\t"
		"addl $4, %%esp\n\t"
		"call 2f\n"
		"2:\tpopl %%ecx\n\t"
		"movl %%eax, (_sj_out-2b)(%%ecx)\n\t"
		"movl %%ebx, (_sj_out+4-2b)(%%ecx)\n\t"
		"movl %%esi, (_sj_out+8-2b)(%%ecx)\n\t"
		"movl %%edi, (_sj_out+12-2b)(%%ecx)\n\t"
		"movl (_sj_saved-2b)(%%ecx), %%ebx\n\t"
		"movl (_sj_saved+4-2b)(%%ecx), %%esi\n\t"
		"movl (_sj_saved+8-2b)(%%ecx), %%edi"
		:
		:
		: "eax", "ecx", "edx", "memory", "cc");
	int rc = (int)sj_out[0];
	if (rc == 0) {
		stage = 1;
		do_longjmp(0);
	}
	if (stage == 1 && rc == 1) {
		uint32_t got_b = sj_out[1], got_s = sj_out[2], got_d = sj_out[3];
		if (got_b != 0x12345678u || got_s != 0x9abcdef0u || got_d != 0xdeadbeefu) {
			printf("setjmp regs mismatch %x %x %x\n", got_b, got_s, got_d);
			return 1;
		}
		stage = 2;
		do_longjmp(42);
	}
	if (stage != 2 || rc != 42) return 2;
	return 0;
#else
	volatile int stage = 0;
	int rc = setjmp(g_jb);
	if (rc == 0) {
		stage = 1;
		do_longjmp(0);
	}
	if (stage == 1 && rc == 1) {
		stage = 2;
		do_longjmp(42);
	}
	return (stage == 2 && rc == 42) ? 0 : 2;
#endif
}

static int test_pty(void)
{
	int tty = isatty(0);
	printf("pty isatty=%d\n", tty);
	if (tty != 1) return 1;
#ifdef __i386__
	struct guest_termios32 t;
	memset(&t, 0xaa, sizeof t);
	if (ioctl(0, TEST_TIOCGETA, &t) != 0) {
		printf("TIOCGETA failed errno=%d\n", errno);
		return 2;
	}
	for (int i = 0; i < 8; i++) {
		if (t.canary[i] != 0xaa) {
			printf("TIOCGETA canary clobbered at %d\n", i);
			return 3;
		}
	}
	printf("iflag=0x%x oflag=0x%x cflag=0x%x lflag=0x%x\n",
		(unsigned)t.c_iflag, (unsigned)t.c_oflag, (unsigned)t.c_cflag, (unsigned)t.c_lflag);
	printf("cc=");
	for (int i = 0; i < 20; i++) printf("%02x", t.c_cc[i]);
	printf("\nispeed=%u ospeed=%u\n", (unsigned)t.c_ispeed, (unsigned)t.c_ospeed);
#else
	struct termios t;
	memset(&t, 0, sizeof t);
	if (ioctl(0, TIOCGETA, &t) != 0) {
		printf("TIOCGETA failed errno=%d\n", errno);
		return 2;
	}
	printf("iflag=0x%x oflag=0x%x cflag=0x%x lflag=0x%x\n",
		(unsigned)(uint32_t)t.c_iflag, (unsigned)(uint32_t)t.c_oflag,
		(unsigned)(uint32_t)t.c_cflag, (unsigned)(uint32_t)t.c_lflag);
	printf("cc=");
	for (int i = 0; i < 20; i++) printf("%02x", (unsigned)t.c_cc[i]);
	printf("\nispeed=%u ospeed=%u\n", (unsigned)(uint32_t)t.c_ispeed, (unsigned)(uint32_t)t.c_ospeed);
#endif
	return 0;
}

/* 64-bit division, remainder and shifts: on i386 these are calls into libSystem. The host computes the same expressions natively.
 * Division by zero and INT64_MIN / -1 are not defined and not run. minsize makes clang call the shift helpers too. */
__attribute__((noinline, minsize)) static void div64_row(unsigned long long a, unsigned long long b, unsigned long long out[7])
{
	volatile unsigned long long va = a, vb = b;
	volatile int n = (int)(b & 63);
	int ovf = va == 0x8000000000000000ULL && vb == ~0ULL;
	out[0] = va / vb;
	out[1] = va % vb;
	out[2] = ovf ? 0 : (unsigned long long)((long long)va / (long long)vb); /* volatile reads: the quotient and remainder stay two calls */
	out[3] = ovf ? 0 : (unsigned long long)((long long)va % (long long)vb);
	out[4] = va << n;
	out[5] = va >> n;
	out[6] = (unsigned long long)((long long)va >> n);
}

static void test_div64(void)
{
	static const unsigned long long edge[][2] = {
		{ 7, 2 }, { -7ULL, 2 }, { 7, -2ULL }, { -7ULL, -2ULL }, { 3, 10 }, { -3ULL, 10 }, { 0, 5 },
		{ 0x8000000000000000ULL, 1 }, { 0x8000000000000000ULL, 2 }, { 0x123456789abcdef0ULL, 0x100000001ULL },
		{ -81985529216486896LL, 0x300000000ULL }, { ~0ULL, 0x8000000000000001ULL }, { ~0ULL, ~0ULL - 1 }, { 5, 0x500000000ULL },
		{ 0xfedcba9876543210ULL, 32 }, { 0xfedcba9876543210ULL, 63 }, { 0xfedcba9876543210ULL, 64 },
	};
	unsigned long long r[7], h = 0, x = 0x9e3779b97f4a7c15ULL;
	for (unsigned i = 0; i < sizeof edge / sizeof edge[0]; i++) {
		div64_row(edge[i][0], edge[i][1], r);
		printf("div64 %llx %llx: %llx %llx %llx %llx %llx %llx %llx\n", edge[i][0], edge[i][1], r[0], r[1], r[2], r[3], r[4], r[5], r[6]);
	}
	for (int i = 0; i < 10000; i++) {
		unsigned long long v[2];
		for (int k = 0; k < 2; k++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; v[k] = x; }
		if (i & 1) v[1] >>= v[0] & 63; /* small divisors too */
		if (!v[1]) v[1] = 1;
		div64_row(v[0], v[1], r);
		for (int k = 0; k < 7; k++) h = (h ^ r[k]) * 0x100000001b3ULL;
	}
	printf("div64 10000 pairs %llx\n", h);
}

int main(int argc, char **argv)
{
	if (argc == 2 && strcmp(argv[1], "pty") == 0) exit(test_pty());
	if (argc != 3) {
		fprintf(stderr, "usage: libc_test DIR SYMLINK\n");
		return 2;
	}
	const char *dir = argv[1];
	const char *link_path = argv[2];

	/* 1. malloc/calloc/realloc/free + 16-byte alignment */
	size_t sizes[] = { 1, 7, 16, 17, 32, 100, 129, 1000, 0x20001 };
	for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
		unsigned char *p = malloc(sizes[i]);
		if (!p || ((uintptr_t)p & 15u) != 0) {
			printf("malloc align fail sz=%u\n", (unsigned)sizes[i]);
			return 10;
		}
		memset(p, (int)(0x30 + i), sizes[i]);
		p = realloc(p, sizes[i] + 64);
		if (!p || ((uintptr_t)p & 15u) != 0 || p[0] != (unsigned char)(0x30 + i)) {
			printf("realloc fail sz=%u\n", (unsigned)sizes[i]);
			return 11;
		}
		free(p);
	}
	unsigned char *z = calloc(16, 32);
	if (!z) return 12;
	for (int i = 0; i < 512; i++) if (z[i] != 0) return 13;
	free(z);
	errno = 0;
	volatile size_t ov_n = (size_t)-1 / 2 + 1;
	void *ov = calloc(ov_n, 4);
	if (ov != NULL || errno != ENOMEM) {
		printf("calloc overflow fail errno=%d\n", errno);
		return 14;
	}
	printf("malloc=ok\n");

	/* 2. printf/snprintf formatting */
	char buf[128];
	int sn = snprintf(buf, sizeof buf, "d=%d x=%x ll=%lld p=%p f=%.3f", -42, 0xbeefu, 1234567890123LL, (void *)0, 3.125);
	printf("snprintf=%d [%s]\n", sn, buf);

	/* 3. fopen/fwrite/fseek/ftell/fread/fclose */
	char fpath[256], fpath2[256], dpath[256];
	snprintf(fpath, sizeof fpath, "%s/io.bin", dir);
	snprintf(fpath2, sizeof fpath2, "%s/io2.bin", dir);
	snprintf(dpath, sizeof dpath, "%s/sub", dir);
	FILE *fp = fopen(fpath, "w+b");
	if (!fp) return 20;
	const char msg[] = "0123456789abcdef";
	if (fwrite(msg, 1, 16, fp) != 16) return 21;
	if (fseek(fp, 4, SEEK_SET) != 0 || ftell(fp) != 4) return 22;
	char rbuf[16] = { 0 };
	if (fread(rbuf, 1, 8, fp) != 8) return 23;
	if (fseek(fp, 0, SEEK_END) != 0 || ftell(fp) != 16) return 24;
	fclose(fp);
	printf("stdio=[%.8s]\n", rbuf);

	/* 4. qsort/bsearch */
	int arr[] = { 42, -5, 17, 0, 99, 17, -100, 3 };
	size_t n = sizeof arr / sizeof arr[0];
	qsort(arr, n, sizeof arr[0], cmp_int);
	int key = 17, miss = 18;
	int *found = bsearch(&key, arr, n, sizeof arr[0], cmp_int);
	int *none = bsearch(&miss, arr, n, sizeof arr[0], cmp_int);
	if (!found || *found != 17 || none != NULL) return 30;
	printf("qsort=%d,%d,%d,%d,%d,%d,%d,%d\n", arr[0], arr[1], arr[2], arr[3], arr[4], arr[5], arr[6], arr[7]);

	/* 5. strtol/strtod */
	char *end = NULL;
	long v1 = strtol("  -1234xyz", &end, 10);
	long v2 = strtol("0xff!", &end, 0);
	double d1 = strtod("12.5e-1!", &end);
	printf("str=%ld,%ld,%.4f,end=%s\n", v1, v2, d1, end);

	/* 6. setjmp/longjmp */
	int sj = test_setjmp_regs();
	if (sj != 0) {
		printf("setjmp fail=%d\n", sj);
		return 40;
	}
	printf("setjmp=ok\n");

	/* 7. getenv */
	const char *ev = getenv("I386_LIBC_TEST");
	const char *miss_ev = getenv("I386_LIBC_NO_SUCH");
	printf("getenv=%s,%d\n", ev ? ev : "MISSING", miss_ev == NULL);

	/* 8. isatty on regular/pipe fd */
	errno = 0;
	int tty = isatty(1);
	printf("isatty1=%d,enotty=%d\n", tty, errno == ENOTTY);

	/* 9. getentropy */
	if (host_getentropy(0, 0) != 0) return 49;
	unsigned char e1[32] = { 0 }, e2[32] = { 0 }, e256[256];
	if (host_getentropy(e1, 32) != 0 || host_getentropy(e2, 32) != 0) return 50;
	if (memcmp(e1, e2, 32) == 0) return 51;
	if (host_getentropy(e256, 256) != 0) return 52;
	errno = 0;
	unsigned char e257[257];
	int gr = host_getentropy(e257, 257);
	printf("getentropy=%d,einval=%d\n", gr, errno == EINVAL);

	/* 9b. 64-bit signed division (including INT64_MIN / 1) */
	volatile long long dv_min = (-9223372036854775807LL - 1LL);
	volatile long long dv_one = 1LL;
	volatile long long dv_neg = -7LL;
	lldiv_t q1 = lldiv(dv_min, dv_one);
	lldiv_t q2 = lldiv(42LL, dv_neg);
	printf("lldiv=%lld,%lld,%lld,%lld\n", q1.quot, q1.rem, q2.quot, q2.rem);

	test_div64();

	/* 10. mkdir/rmdir/rename/readlink/ftruncate/umask/issetugid */
	if (mkdir(dpath, 0755) != 0) return 60;
	errno = 0;
	int md2 = mkdir(dpath, 0755);
	printf("mkdir_dup=%d,eexist=%d\n", md2, errno == EEXIST);
	if (rmdir(dpath) != 0) return 61;
	errno = 0;
	int rd2 = rmdir(dpath);
	printf("rmdir_miss=%d,enoent=%d\n", rd2, errno == ENOENT);
	if (rename(fpath, fpath2) != 0) return 62;
	char lbuf[64] = { 0 };
	long lsz = readlink(link_path, lbuf, sizeof lbuf - 1);
	if (lsz <= 0) return 63;
	lbuf[lsz] = 0;
	printf("readlink=%ld,[%s]\n", lsz, lbuf);
	errno = 0;
	long rl_miss = readlink(dpath, 0, 0);
	int rl_miss_e = errno;
	errno = 0;
	long rl_reg = readlink(fpath2, 0, 0);
	int rl_reg_e = errno;
	long rl_sym = readlink(link_path, 0, 0);
	printf("readlink0=%ld,%d,%ld,%d,%ld\n", rl_miss, rl_miss_e, rl_reg, rl_reg_e, rl_sym);
	int fd = open(fpath2, O_RDWR);
	if (fd < 0) return 64;
	if (ftruncate(fd, 5) != 0) return 65;
	off_t sz1 = lseek(fd, 0, SEEK_END);
	if (ftruncate(fd, 4294967300LL) != 0) return 66;
	off_t sz2 = lseek(fd, 0, SEEK_END);
	close(fd);
	printf("ftruncate=%lld,%lld\n", (long long)sz1, (long long)sz2);
	unsigned short oldm = umask(0077);
	unsigned short gotm = umask(oldm);
	printf("umask_rt=%o\n", (unsigned)gotm);
	printf("issetugid=%d\n", issetugid());

	/* 11. atexit (LIFO + stdio flush) */
	if (atexit(on_exit_1) != 0 || atexit(on_exit_2) != 0) return 70;
	exit(0);
	return 0;
}
