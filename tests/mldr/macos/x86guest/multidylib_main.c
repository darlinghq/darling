/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 x86_64 multi-dylib test guest: checks post-order constructor
 * execution across 0x9 and 0x16 sections, 16B stack alignment, cross-dylib
 * calls and data imports, utimes/futimes(NULL), and futimes(dup(1), NULL). */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#if !defined(__x86_64__)
#include <sys/time.h>
#else
extern int dup(int oldfd);
extern int utimes(const char *path, const void *times);
extern int futimes(int fd, const void *times);
#endif

extern int dmath64_seed;
extern void dmath64_record(int tag);
extern int dmath64_order_len(void);
extern int dmath64_order_at(int i);
extern int dmath64_align_ok(void);
extern int dmath64_add(int a, int b);
extern int dextra64_align_ok(void);
extern int dextra64_compute(int a, int b);

static int g_exe_align_ok = 0;
static int g_ctor_argc = 0;
static int g_ctor_argv0_ok = 0;

static int check_sp_align16(void)
{
#if defined(__x86_64__)
	__attribute__((aligned(16))) volatile uint64_t slot[2] = { 0, 0 };
	uintptr_t p = (uintptr_t)slot;
	__asm__ volatile("" : "+r"(p));
	return (p & 15ull) == 0;
#else
	return 1;
#endif
}

__attribute__((constructor)) static void exe_init(int argc, char **argv)
{
	g_exe_align_ok = check_sp_align16();
	g_ctor_argc = argc;
	g_ctor_argv0_ok = (argc >= 1 && argv && argv[0] && argv[0][0] != '\0');
	dmath64_record(3);
}

int main(int argc, char **argv)
{
	if (argc >= 2 && strcmp(argv[1], "guards") == 0) {
		int dfd = dup(1);
		if (dfd < 0) {
			printf("futimes_dup_stdout=dup_fail\n");
			fflush(stdout);
			return 2;
		}
		errno = 0;
		int rc = futimes(dfd, 0);
		int e = errno;
		close(dfd);
		printf("futimes_dup_stdout=%d/%d\n", rc, e);
		fflush(stdout);
		return (rc == -1 && e == 9) ? 0 : 3;
	}

	int n = dmath64_order_len();
	printf("order=");
	for (int i = 0; i < n; i++)
		printf("%s%d", i ? "," : "", dmath64_order_at(i));
	printf("\n");
	printf("align=%d,%d,%d ctor_args=%d/%d\n",
		dmath64_align_ok(), dextra64_align_ok(), g_exe_align_ok,
		g_ctor_argc, g_ctor_argv0_ok);
	printf("seed=%d add=%d compute=%d\n",
		dmath64_seed, dmath64_add(7, 5), dextra64_compute(7, 5));

	int ut_ok = 0, fut_ok = 0;
	if (argc >= 2) {
		char path[256];
		int pn = snprintf(path, sizeof path, "%s/ut_null.tmp", argv[1]);
		int fd = (pn > 0 && (size_t)pn < sizeof path) ? open(path, O_CREAT | O_RDWR | O_TRUNC, 0600) : -1;
		if (fd >= 0) {
			ut_ok = (utimes(path, 0) == 0);
			fut_ok = (futimes(fd, 0) == 0);
			close(fd);
			unlink(path);
		}
	}
	printf("ut_null=%d fut_null=%d\n", ut_ok, fut_ok);
	fflush(stdout);
	return (ut_ok && fut_ok) ? 0 : 1;
}
