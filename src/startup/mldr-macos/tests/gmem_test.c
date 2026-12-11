/* SPDX-License-Identifier: GPL-3.0-only */
/* Tests for mldr-macos/gmem.c: targeted rules, then a seeded differential run against a per-4K model.
 * Host protections come from mach_vm_region, not gmem's table. Env GMEM_OPS sets the op count. */
#include "gmem.h"
#include <fcntl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include <unistd.h>

#define BASE 0x10000000000ULL
#define NP 256 /* 4K pages in the window */
#define SZ (NP * 4096UL)
#define P 4096UL
#define R GMEM_PROT_READ
#define W GMEM_PROT_WRITE
#define X GMEM_PROT_EXEC
#define PRIV (GMEM_MAP_PRIVATE | GMEM_MAP_ANON)
#define FILEPRIV GMEM_MAP_PRIVATE
#define FILESZ (6 * 16384 + 5000)

static int checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)
#define EQ(a, b) do { long _a = (a), _b = (b); checks++; if (_a != _b) { printf("FAIL %s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #a, _a, _b); exit(1); } } while (0)

static uint8_t filebuf[FILESZ];
static int fd_ro;

static uint64_t pg(unsigned i) { return BASE + i * P; }

static int host_prot(uint64_t a)
{
	mach_vm_address_t addr = a;
	mach_vm_size_t sz;
	vm_region_basic_info_data_64_t info;
	mach_msg_type_number_t cnt = VM_REGION_BASIC_INFO_COUNT_64;
	mach_port_t obj;
	if (mach_vm_region(mach_task_self(), &addr, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &cnt, &obj)) return -1;
	return (addr <= a && a < addr + sz) ? info.protection : -2;
}

static void setup(void) { EQ(gmem_init(BASE, SZ), 0); }
static void teardown(void) { EQ(gmem_fini(), 0); }
static void fill(unsigned i, unsigned n, int v) { memset((void *)pg(i), v, n * P); }
static int is_zero(unsigned i)
{
	const uint8_t *p = (const uint8_t *)pg(i);
	for (unsigned k = 0; k < P; k++) if (p[k]) return 0;
	return 1;
}

static void t_init(void)
{
	EQ(gmem_init(BASE + 4096, SZ), GMEM_EINVAL);
	EQ(gmem_init(BASE, SZ + 4096), GMEM_EINVAL);
	EQ(gmem_init(BASE, 0), GMEM_EINVAL);
	EQ(gmem_init(0xFFFFFFFFFFFFC000ULL, 0x8000), GMEM_EOVERFLOW);
	void *busy = mmap((void *)BASE, 16384, PROT_READ, MAP_PRIVATE | MAP_ANON, -1, 0);
	CHECK(busy == (void *)BASE);
	EQ(gmem_init(BASE, SZ), GMEM_EADDRNOTAVAIL);
	munmap(busy, 16384);
	setup();
	EQ(gmem_init(BASE, SZ), GMEM_EBUSY);
	EQ(host_prot(BASE), 0);
	teardown();
}

static void t_negative(void)
{
	setup();
	EQ(gmem_map(pg(0), 0, R, PRIV, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0) + 1, P, R, PRIV, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P + 1, R, PRIV, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P, 8, PRIV, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P, R, GMEM_MAP_ANON, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P, R, PRIV | GMEM_MAP_SHARED, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P, R, GMEM_MAP_SHARED | GMEM_MAP_ANON, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P, R, PRIV | 0x10, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P, R, FILEPRIV, fd_ro, 100), GMEM_EINVAL);
	EQ(gmem_map(pg(0), P, R, FILEPRIV, fd_ro, -4096), GMEM_EINVAL);
	EQ(gmem_map(0xFFFFFFFFFFFFF000ULL, 0x2000, R, PRIV, -1, 0), GMEM_EOVERFLOW);
	EQ(gmem_map(BASE - P, P, R, PRIV, -1, 0), GMEM_ERANGE);
	EQ(gmem_map(BASE + SZ, P, R, PRIV, -1, 0), GMEM_ERANGE);
	EQ(gmem_map(BASE + SZ - P, 2 * P, R, PRIV, -1, 0), GMEM_ERANGE);
	EQ(gmem_map(BASE - P, 2 * P, R, PRIV, -1, 0), GMEM_ERANGE);
	EQ(gmem_unmap(pg(0), 0), GMEM_EINVAL);
	EQ(gmem_unmap(pg(0) + 8, P), GMEM_EINVAL);
	EQ(gmem_unmap(0xFFFFFFFFFFFFF000ULL, 0x2000), GMEM_EOVERFLOW);
	EQ(gmem_unmap(BASE + SZ, P), GMEM_ERANGE);
	EQ(gmem_protect(pg(0), 0, R), GMEM_EINVAL);
	EQ(gmem_protect(pg(0), P, 8), GMEM_EINVAL);
	EQ(gmem_protect(0xFFFFFFFFFFFFF000ULL, 0x2000, R), GMEM_EOVERFLOW);
	EQ(gmem_protect(BASE - P, P, R), GMEM_ERANGE);
	EQ(gmem_protect(pg(0), P, R), GMEM_ENOMEM);
	EQ(gmem_query(BASE - 1), GMEM_ERANGE);
	EQ(gmem_query(BASE + SZ), GMEM_ERANGE);
	EQ(gmem_query(pg(0)), GMEM_ENOMEM);
	EQ(gmem_check(pg(0), 1, R), GMEM_EFAULT);
	EQ(gmem_check(0xFFFFFFFFFFFFF000ULL, 0x2000, R), GMEM_EOVERFLOW);
	EQ(gmem_check(BASE - 1, 2, R), GMEM_ERANGE);
	EQ(gmem_check(BASE + SZ - 1, 2, R), GMEM_ERANGE);
	EQ(gmem_check(pg(0), 0, W), 0);
	EQ(gmem_check(pg(0), 1, 8), GMEM_EINVAL);
	/* overlap: partial and full, and a failed map must leave the first mapping alone */
	EQ(gmem_map(pg(2), 2 * P, R | W, PRIV, -1, 0), (long)pg(2));
	fill(2, 2, 0x5a);
	EQ(gmem_map(pg(1), 2 * P, R, PRIV, -1, 0), GMEM_EEXIST);
	EQ(gmem_map(pg(3), 2 * P, R, PRIV, -1, 0), GMEM_EEXIST);
	EQ(gmem_map(pg(2), 2 * P, R, PRIV, -1, 0), GMEM_EEXIST);
	EQ(gmem_query(pg(1)), GMEM_ENOMEM);
	EQ(gmem_query(pg(4)), GMEM_ENOMEM);
	EQ(gmem_query(pg(2)), R | W);
	CHECK(((uint8_t *)pg(3))[100] == 0x5a);
	/* bad fd passes the host error through and leaves nothing behind */
	EQ(gmem_map(pg(8), P, R | W, FILEPRIV, 999, 0), -9);
	EQ(gmem_query(pg(8)), GMEM_ENOMEM);
	EQ(host_prot(pg(8) & ~16383ULL), 0);
	teardown();
	EQ(gmem_map(pg(0), P, R, PRIV, -1, 0), GMEM_EINVAL); /* not initialised */
}

static void t_bounds(void)
{
	setup();
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_map(pg(NP - 1), P, R | W, PRIV, -1, 0), (long)pg(NP - 1));
	fill(0, 1, 1); fill(NP - 1, 1, 2);
	EQ(gmem_unmap(pg(0), SZ), 0);
	EQ(gmem_query(pg(0)), GMEM_ENOMEM);
	EQ(gmem_query(pg(NP - 1)), GMEM_ENOMEM);
	EQ(gmem_map(pg(0), SZ, R | W, PRIV, -1, 0), (long)pg(0));
	CHECK(is_zero(0) && is_zero(NP - 1));
	teardown();
}

static void t_wx(void)
{
	setup();
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_map(pg(1), P, R | X, PRIV, -1, 0), GMEM_EWXUNION);
	EQ(gmem_query(pg(1)), GMEM_ENOMEM);
	EQ(gmem_map(pg(4), P, R | X, PRIV, -1, 0), (long)pg(4)); /* next host page: fine */
	EQ(host_prot(pg(4)), R | X);
	EQ(gmem_map(pg(1), P, R, PRIV, -1, 0), (long)pg(1));
	EQ(gmem_protect(pg(1), P, R | X), GMEM_EWXUNION);
	EQ(gmem_query(pg(1)), R);
	EQ(host_prot(pg(0)), R | W);
	EQ(gmem_protect(pg(0), 2 * P, R | X), 0); /* both at once: no W left */
	EQ(host_prot(pg(0)), R | X);
	EQ(gmem_protect(pg(2), P, 0), GMEM_ENOMEM);
	/* a W page joins an X page in one host page only after the X is gone */
	EQ(gmem_protect(pg(1), P, R | W), GMEM_EWXUNION);
	EQ(gmem_protect(pg(0), 2 * P, R | W), 0);
	teardown();
	setup();
	/* a single page asking W|X is refused by the host, not by the union rule, and rolls back */
	EQ(gmem_map(pg(0), P, R | W | X, PRIV, -1, 0), -13);
	EQ(gmem_query(pg(0)), GMEM_ENOMEM);
	EQ(host_prot(pg(0)), 0);
	EQ(gmem_map(pg(0), P, R, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_protect(pg(0), P, R | W | X), -13);
	EQ(gmem_query(pg(0)), R);
	EQ(host_prot(pg(0)), R);
	/* unmapping the W page lets an X page in; mixing again fails */
	EQ(gmem_protect(pg(0), P, R | W), 0);
	EQ(gmem_map(pg(1), P, R | X, PRIV, -1, 0), GMEM_EWXUNION);
	EQ(gmem_unmap(pg(0), P), 0);
	EQ(gmem_map(pg(1), P, R | X, PRIV, -1, 0), (long)pg(1));
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), GMEM_EWXUNION);
	teardown();
}

static void t_partial_unmap(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	fill(0, 4, 0xaa);
	EQ(gmem_unmap(pg(1), P), 0);
	EQ(host_prot(pg(0)), R | W); /* host page stays */
	CHECK(is_zero(1));
	CHECK(((uint8_t *)pg(0))[P - 1] == 0xaa && ((uint8_t *)pg(2))[0] == 0xaa && ((uint8_t *)pg(3))[P - 1] == 0xaa);
	EQ(gmem_query(pg(1)), GMEM_ENOMEM);
	EQ(gmem_check(pg(1), 1, R), GMEM_EFAULT);
	EQ(gmem_map(pg(1), P, R | W, PRIV, -1, 0), (long)pg(1));
	CHECK(is_zero(1));
	/* the same through a host page that is read-only: the zero fill needs a temporary W */
	fill(1, 1, 0xbb);
	EQ(gmem_protect(pg(0), 4 * P, R), 0);
	EQ(host_prot(pg(0)), R);
	EQ(gmem_unmap(pg(2), P), 0);
	EQ(host_prot(pg(0)), R);
	CHECK(is_zero(2));
	CHECK(((uint8_t *)pg(1))[7] == 0xbb && ((uint8_t *)pg(3))[7] == 0xaa);
	/* remaining prot shrinks with the unmapped pages */
	EQ(gmem_protect(pg(0), P, R | X), 0);
	EQ(gmem_protect(pg(0), 2 * P, R | W), 0);
	EQ(gmem_protect(pg(3), P, 0), 0);
	EQ(gmem_unmap(pg(0), 2 * P), 0);
	EQ(host_prot(pg(0)), 0); /* only the PROT_NONE page is left: host prot = its union */
	EQ(gmem_unmap(pg(3), P), 0);
	EQ(host_prot(pg(0)), 0);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	CHECK(is_zero(0) && is_zero(1) && is_zero(2) && is_zero(3));
	/* unmap spanning holes and a partial first and last host page */
	EQ(gmem_unmap(pg(0), SZ), 0);
	EQ(gmem_map(pg(1), 3 * P, R | W, PRIV, -1, 0), (long)pg(1));
	EQ(gmem_map(pg(6), 4 * P, R | W, PRIV, -1, 0), (long)pg(6));
	fill(1, 3, 1); fill(6, 4, 2);
	EQ(gmem_unmap(pg(2), 6 * P), 0); /* pages 2..7, with a hole */
	CHECK(((uint8_t *)pg(1))[0] == 1 && is_zero(2) && is_zero(3) && host_prot(pg(4)) == 0);
	CHECK(((uint8_t *)pg(8))[0] == 2 && ((uint8_t *)pg(9))[0] == 2);
	teardown();
}

static void t_none_subrange(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	fill(0, 4, 0x33);
	EQ(gmem_protect(pg(2), P, 0), 0);
	EQ(host_prot(pg(0)), R | W); /* host stays accessible */
	EQ(gmem_query(pg(2)), 0);
	EQ(gmem_check(pg(2), 1, R), GMEM_EACCES);
	EQ(gmem_check(pg(1), 2 * P, R), GMEM_EACCES); /* spans into the none page */
	EQ(gmem_check(pg(0), 2 * P, R | W), 0);
	EQ(gmem_check(pg(0) + P - 1, 2, R), 0);
	EQ(gmem_check(pg(1) + P - 1, 2, R), GMEM_EACCES);
	EQ(gmem_protect(pg(2), P, R), 0);
	EQ(gmem_check(pg(2), P, R), 0);
	EQ(gmem_check(pg(2), P, W), GMEM_EACCES);
	EQ(gmem_check(pg(0), 4 * P, R), 0);
	CHECK(((uint8_t *)pg(2))[5] == 0x33);
	/* every page none: host drops to none but the data survives */
	EQ(gmem_protect(pg(0), 4 * P, 0), 0);
	EQ(host_prot(pg(0)), 0);
	EQ(gmem_protect(pg(0), 4 * P, R), 0);
	CHECK(((uint8_t *)pg(3))[5] == 0x33);
	teardown();
}

static void t_files(void)
{
	setup();
	/* private, 4K offset (not host aligned) */
	EQ(gmem_map(pg(0), 3 * P, R | W, FILEPRIV, fd_ro, 4096), (long)pg(0));
	CHECK(memcmp((void *)pg(0), filebuf + 4096, 3 * P) == 0);
	((uint8_t *)pg(0))[0] ^= 0xff; /* a copy: writes never reach the file */
	uint8_t chk[4];
	CHECK(pread(fd_ro, chk, 4, 4096) == 4 && chk[0] == filebuf[4096]);
	/* EOF in the middle of a page and entirely past EOF read as zero */
	EQ(gmem_map(pg(8), 3 * P, R, FILEPRIV, fd_ro, FILESZ / P * P), (long)pg(8));
	CHECK(memcmp((void *)pg(8), filebuf + FILESZ / P * P, FILESZ % P) == 0);
	for (unsigned k = FILESZ % P; k < P; k++) CHECK(((uint8_t *)pg(8))[k] == 0);
	CHECK(is_zero(9) && is_zero(10));
	/* exec on a file copy: mapped without X then protected, accepted */
	EQ(gmem_map(pg(12), P, R | X, FILEPRIV, fd_ro, 0), (long)pg(12));
	EQ(host_prot(pg(12)), R | X);
	CHECK(memcmp((void *)pg(12), filebuf, 64) == 0);
	/* shared: 4K offset and anonymous refused, aligned works and reads the file */
	EQ(gmem_map(pg(16), 4 * P, R, GMEM_MAP_SHARED, fd_ro, 4096), GMEM_EINVAL);
	EQ(gmem_map(pg(16), 4 * P, R, GMEM_MAP_SHARED | GMEM_MAP_ANON, -1, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(17), 4 * P, R, GMEM_MAP_SHARED, fd_ro, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(16), 3 * P, R, GMEM_MAP_SHARED, fd_ro, 0), GMEM_EINVAL);
	EQ(gmem_map(pg(16), 4 * P, R | W, GMEM_MAP_SHARED, fd_ro, 0), -13); /* read-only fd */
	EQ(gmem_query(pg(16)), GMEM_ENOMEM);
	EQ(host_prot(pg(16)), 0);
	EQ(gmem_map(pg(16), 8 * P, R, GMEM_MAP_SHARED, fd_ro, 16384), (long)pg(16));
	CHECK(memcmp((void *)pg(16), filebuf + 16384, 8 * P) == 0);
	EQ(gmem_map(pg(20), P, R, PRIV, -1, 0), GMEM_EEXIST);
	EQ(gmem_map(pg(17), 4 * P, R, GMEM_MAP_SHARED, fd_ro, 0), GMEM_EINVAL); /* alignment wins over overlap */
	EQ(gmem_unmap(pg(17), P), GMEM_EINVAL); /* partial shared host page */
	EQ(gmem_unmap(pg(16), 3 * P), GMEM_EINVAL);
	EQ(gmem_query(pg(17)), R);
	EQ(gmem_protect(pg(17), P, 0), 0); /* protect is logical and fine */
	EQ(gmem_protect(pg(17), P, R | W), -13); /* host refuses W on a read-only file */
	EQ(gmem_query(pg(17)), 0);
	EQ(gmem_protect(pg(17), P, R | X), 0);
	EQ(gmem_unmap(pg(16), 4 * P), 0);
	EQ(gmem_query(pg(17)), GMEM_ENOMEM);
	EQ(gmem_query(pg(20)), R);
	EQ(gmem_map(pg(16), 4 * P, R, PRIV, -1, 0), (long)pg(16));
	CHECK(is_zero(16) && is_zero(19));
	teardown();
}

static void t_check(void)
{
	setup();
	EQ(gmem_map(pg(0), 2 * P, R, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_map(pg(2), P, R | W, PRIV, -1, 0), (long)pg(2));
	EQ(gmem_map(pg(3), P, R | X, PRIV, -1, 0), GMEM_EWXUNION);
	EQ(gmem_check(pg(0), 3 * P, R), 0);
	EQ(gmem_check(pg(0), 3 * P, R | W), GMEM_EACCES);
	EQ(gmem_check(pg(2), P, R | W), 0);
	EQ(gmem_check(pg(2), P + 1, R), GMEM_EFAULT);
	EQ(gmem_check(pg(2) + P - 1, 1, R), 0);
	EQ(gmem_check(pg(0), 1, 0), 0);
	EQ(gmem_check(pg(0), 1, X), GMEM_EACCES);
	teardown();
}

int main(int argc, char **argv)
{
	if (argc < 2) { fprintf(stderr, "usage: gmem_test DIR\n"); return 2; }
	if (sysconf(_SC_PAGESIZE) != 16384) { printf("SKIP: host page size is not 16K\n"); return 0; }
	char path[1024];
	snprintf(path, sizeof path, "%s/gmem_file.bin", argv[1]);
	for (unsigned i = 0; i < FILESZ; i++) filebuf[i] = (uint8_t)(i * 2654435761u >> 13) | 1;
	FILE *f = fopen(path, "wb");
	CHECK(f && fwrite(filebuf, 1, FILESZ, f) == FILESZ);
	fclose(f);
	fd_ro = open(path, O_RDONLY);
	CHECK(fd_ro >= 0);
	t_init(); t_negative(); t_bounds(); t_wx(); t_partial_unmap(); t_none_subrange(); t_files(); t_check();
	printf("gmem_test: PASS (%d checks)\n", checks);
	return 0;
}
