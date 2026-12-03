#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fex/fex_abi32.h"

static int failures = 0;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// A field of the i386 stat64 read at its byte offset from the public layout, independent of the struct.
static uint64_t at(const struct i386_stat64* st, size_t offset, size_t size)
{
	uint64_t v = 0;
	memcpy(&v, (const uint8_t*)st + offset, size);
	return v;
}

static void test_stat(void)
{
	struct arm64_kernel_stat host;
	memset(&host, 0xaa, sizeof(host));
	host.st_dev = 0x0000000100000802ULL;
	host.st_ino = 0x123456789abcULL;
	host.st_mode = 0100644;
	host.st_nlink = 3;
	host.st_uid = 1000;
	host.st_gid = 1001;
	host.st_rdev = 0x501;
	host.st_size = 0x100000005LL;
	host.st_blksize = 4096;
	host.st_blocks = 0x200000001LL;
	host.st_atime_sec = 0x100000001LL;
	host.st_atime_nsec = 11;
	host.st_mtime_sec = 1700000000;
	host.st_mtime_nsec = 22;
	host.st_ctime_sec = 1700000001;
	host.st_ctime_nsec = 33;

	struct i386_stat64 guest;
	memset(&guest, 0x55, sizeof(guest));
	fex_stat_host_to_i386(&host, &guest);
	check(at(&guest, 0, 8) == 0x0000000100000802ULL, "st_dev at offset 0");
	check(at(&guest, 8, 4) == 0, "the pad after st_dev is zero");
	check(at(&guest, 12, 4) == 0x56789abcULL, "the 32-bit inode at offset 12 is the truncated one");
	check(at(&guest, 88, 8) == 0x123456789abcULL, "the full inode is last, at offset 88");
	check(at(&guest, 16, 4) == 0100644 && at(&guest, 20, 4) == 3, "mode and nlink at 16 and 20");
	check(at(&guest, 24, 4) == 1000 && at(&guest, 28, 4) == 1001, "uid and gid at 24 and 28");
	check(at(&guest, 32, 8) == 0x501 && at(&guest, 40, 4) == 0, "st_rdev at 32 with its pad");
	check(at(&guest, 44, 8) == 0x100000005ULL, "a size over 4 GiB is kept at offset 44");
	check(at(&guest, 52, 4) == 4096, "st_blksize at 52");
	check(at(&guest, 56, 8) == 0x200000001ULL, "st_blocks at 56");
	check(at(&guest, 64, 4) == 1 && at(&guest, 68, 4) == 11, "atime is truncated to 32 bits, with its nanoseconds");
	check(at(&guest, 72, 4) == 1700000000 && at(&guest, 76, 4) == 22, "mtime at 72");
	check(at(&guest, 80, 4) == 1700000001 && at(&guest, 84, 4) == 33, "ctime at 80");
}

static void test_time(void)
{
	struct i386_timespec ts = { -5, -1 };
	struct timespec host;
	fex_timespec_i386_to_host(&ts, &host);
	check(host.tv_sec == -5 && host.tv_nsec == -1, "guest timespec fields are sign-extended");
	struct i386_timeval tv = { 7, 999999 };
	struct timeval htv;
	fex_timeval_i386_to_host(&tv, &htv);
	check(htv.tv_sec == 7 && htv.tv_usec == 999999, "guest timeval is widened");

	host.tv_sec = 2147483647;
	host.tv_nsec = 5;
	check(fex_timespec_host_to_i386(&host, &ts) == 0 && ts.tv_sec == 2147483647 && ts.tv_nsec == 5, "the last 32-bit second converts");
	host.tv_sec = 2147483648LL;
	check(fex_timespec_host_to_i386(&host, &ts) == -EOVERFLOW, "the next second is EOVERFLOW for a timespec");
	host.tv_sec = -2147483648LL;
	check(fex_timespec_host_to_i386(&host, &ts) == 0 && ts.tv_sec == INT32_MIN, "the first negative 32-bit second converts");
	host.tv_sec = -2147483649LL;
	check(fex_timespec_host_to_i386(&host, &ts) == -EOVERFLOW, "one before it is EOVERFLOW");
	htv.tv_sec = 4000000000LL;
	check(fex_timeval_host_to_i386(&htv, &tv) == -EOVERFLOW, "a timeval beyond 2038 is EOVERFLOW");
	htv.tv_sec = 100;
	htv.tv_usec = 250000;
	check(fex_timeval_host_to_i386(&htv, &tv) == 0 && tv.tv_sec == 100 && tv.tv_usec == 250000, "a timeval converts");
}

static void test_iovec(void)
{
	static char a[8], b[8];
	struct i386_iovec guest[2] = { { (uint32_t)(uintptr_t)a, 8 }, { (uint32_t)(uintptr_t)b, 3 } };
	struct iovec host[2];
	check(fex_iovec_i386_to_host(guest, host, 2) == 0 && host[0].iov_len == 8 && host[1].iov_len == 3, "iovec lengths are widened");
	check((uint32_t)(uintptr_t)host[1].iov_base == guest[1].iov_base, "iovec bases are the guest addresses zero-extended");
	struct i386_iovec high = { 0xfffff000u, 0xffffffffu };
	check(fex_iovec_i386_to_host(&high, host, 1) == 0 && (uintptr_t)host[0].iov_base == 0xfffff000UL && host[0].iov_len == 0xffffffffUL,
		"an address and length with the top bit set stay unsigned");
	check(fex_iovec_i386_to_host(guest, host, FEX_I386_IOV_MAX + 1) == -EINVAL, "more than 1024 iovecs is EINVAL");
}

int main(void)
{
	test_stat();
	test_time();
	test_iovec();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
