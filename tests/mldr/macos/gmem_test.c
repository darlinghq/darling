/* SPDX-License-Identifier: GPL-3.0-only */
/* Tests for mldr/gmem.c: targeted rules, then a seeded differential run against a per-4K model.
 * Host protections come from mach_vm_region, not gmem's table. Env GMEM_OPS sets the op count. */
#include "gmem.h"
#include <fcntl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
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

static uint8_t filebuf[FILESZ], rwbuf[FILESZ];
static int fd_ro, fd_rw;
static uint64_t rng = 0x9E3779B97F4A7C15ULL;
static uint64_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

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

static void t_protect_rollback(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, 0, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_map(pg(4), 4 * P, R, GMEM_MAP_SHARED, fd_ro, 0), (long)pg(4));
	/* host page 0 gets W first, then the read-only file refuses W: page 0 must go back to none */
	EQ(gmem_protect(pg(3), 2 * P, W), -13);
	EQ(host_prot(pg(0)), 0);
	EQ(host_prot(pg(4)), R);
	EQ(gmem_query(pg(3)), 0);
	EQ(gmem_query(pg(4)), R);
	teardown();
}

static int resident_pages(void)
{
	mach_vm_address_t addr = BASE;
	mach_vm_size_t sz;
	vm_region_extended_info_data_t info;
	mach_msg_type_number_t cnt = VM_REGION_EXTENDED_INFO_COUNT;
	mach_port_t obj;
	if (mach_vm_region(mach_task_self(), &addr, &sz, VM_REGION_EXTENDED_INFO, (vm_region_info_t)&info, &cnt, &obj)) return -1;
	return (int)info.pages_resident;
}

static void t_shared_rw(void)
{
	setup();
	CHECK(pwrite(fd_rw, filebuf, FILESZ, 0) == FILESZ);
	EQ(gmem_map(pg(0), 4 * P, R | W, GMEM_MAP_SHARED, fd_rw, 0), (long)pg(0));
	((uint8_t *)pg(1))[7] = 0xee; /* writes go through to the file */
	uint8_t b = 0;
	CHECK(pread(fd_rw, &b, 1, P + 7) == 1 && b == 0xee);
	/* exec on a shared mapping that is also writable: mmap works, the exec mprotect fails, all is undone */
	EQ(gmem_map(pg(4), 4 * P, R | W | X, GMEM_MAP_SHARED, fd_rw, 0), -13);
	EQ(gmem_query(pg(4)), GMEM_ENOMEM);
	EQ(host_prot(pg(4)), 0);
	CHECK(resident_pages() >= 0);
	EQ(gmem_map(pg(4), 4 * P, R | X, GMEM_MAP_SHARED, fd_rw, 0), (long)pg(4));
	EQ(host_prot(pg(4)), R | X);
	EQ(gmem_protect(pg(4), 4 * P, R | W), 0); /* the fd allows W */
	EQ(gmem_unmap(pg(0), 8 * P), 0);
	/* a shared map must start its last host page inside the file */
	EQ(gmem_map(pg(0), 4 * P, R, GMEM_MAP_SHARED, fd_rw, 6 * 16384), (long)pg(0));
	EQ(gmem_unmap(pg(0), 4 * P), 0);
	EQ(gmem_map(pg(0), 4 * P, R, GMEM_MAP_SHARED, fd_rw, 7 * 16384), GMEM_EINVAL);
	EQ(gmem_map(pg(0), 8 * P, R, GMEM_MAP_SHARED, fd_rw, 6 * 16384), GMEM_EINVAL);
	EQ(gmem_map(pg(0), 4 * P, R, GMEM_MAP_SHARED, 999, 0), -9);
	EQ(gmem_query(pg(0)), GMEM_ENOMEM);
	teardown();
}

static void t_big(void)
{
	/* a private file map over 2 GiB: pread counts above INT_MAX are refused by the host */
	uint64_t big = 3ULL << 30, len = 0xA0000000ULL;
	EQ(gmem_init(BASE, big), 0);
	EQ(gmem_map(BASE, len, R | W, FILEPRIV, fd_ro, 0), (long)BASE);
	CHECK(memcmp((void *)BASE, filebuf, FILESZ) == 0);
	CHECK(((uint8_t *)BASE)[FILESZ] == 0 && ((uint8_t *)BASE)[len - 1] == 0);
	EQ(gmem_query(BASE + len - 1), R | W);
	EQ(gmem_unmap(BASE, len), 0);
	EQ(gmem_fini(), 0);
}

static void t_release(void)
{
	setup();
	/* the copy lands, then the host refuses W|X: the resident pages must be dropped, not just made PROT_NONE */
	EQ(gmem_map(pg(0), 16 * P, R | W | X, FILEPRIV, fd_ro, 0), -13);
	EQ(host_prot(pg(0)), 0);
	EQ(resident_pages(), 0);
	/* a mapped neighbour keeps its host page and its data */
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), (long)pg(0));
	((uint8_t *)pg(0))[9] = 0x77;
	EQ(gmem_map(pg(1), 3 * P, R | W | X, FILEPRIV, fd_ro, 0), -13);
	EQ(host_prot(pg(0)), R | W);
	CHECK(((uint8_t *)pg(0))[9] == 0x77 && is_zero(1));
	teardown();
}

static void t_errno(void)
{
	/* host errors pass through unchanged (here pread on a pipe: ESPIPE); only EWXUNION is outside errno space */
	int pp[2];
	CHECK(pipe(pp) == 0);
	setup();
	EQ(gmem_map(pg(0), 4 * P, R, FILEPRIV, pp[0], 0), -29);
	EQ(gmem_query(pg(0)), GMEM_ENOMEM);
	teardown();
	close(pp[0]); close(pp[1]);
}

static long run_code(uint64_t a, uint32_t v)
{
	((uint32_t *)a)[0] = 0xd2800000 | (v << 5); /* mov x0, #v */
	((uint32_t *)a)[1] = 0xd65f03c0;           /* ret */
	return 0;
}

static void t_icache(void)
{
	setup();
	/* file copy into a host page kept resident by a mapped neighbour must never run stale code */
	EQ(gmem_map(pg(0), P, R, PRIV, -1, 0), (long)pg(0));
	int stale = 0;
	for (uint32_t i = 0; i < 5000; i++) {
		uint32_t v = 1 + (i & 1), code[2] = { 0xd2800000 | (v << 5), 0xd65f03c0 };
		CHECK(pwrite(fd_rw, code, 8, 8192) == 8);
		EQ(gmem_map(pg(1), P, R | X, FILEPRIV, fd_rw, 8192), (long)pg(1));
		stale += ((long (*)(void))pg(1))() != v;
		EQ(gmem_unmap(pg(1), P), 0);
	}
	EQ(stale, 0);
	/* guest writes code into an RW page, then makes it executable */
	EQ(gmem_map(pg(4), P, R | W, PRIV, -1, 0), (long)pg(4));
	for (uint32_t v = 1; v <= 40; v++) {
		run_code(pg(4), v);
		EQ(gmem_protect(pg(4), P, R | X), 0);
		EQ(((long (*)(void))pg(4))(), v);
		EQ(gmem_protect(pg(4), P, R | W), 0);
	}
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

static void t_exec(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	*(uint32_t *)pg(0) = 0xd2800540; /* mov x0, #42 */
	*(uint32_t *)(pg(0) + 4) = 0xd65f03c0; /* ret */
	sys_icache_invalidate((void *)pg(0), 8);
	EQ(gmem_protect(pg(0), 4 * P, R | X), 0);
	EQ(host_prot(pg(0)), R | X);
	EQ(((long (*)(void))pg(0))(), 42);
	/* freeing a neighbouring 4K of an RX host page zero-fills it and keeps the code runnable */
	EQ(gmem_unmap(pg(1), P), 0);
	EQ(host_prot(pg(0)), R | X);
	CHECK(is_zero(1));
	EQ(((long (*)(void))pg(0))(), 42);
	teardown();
}

/* differential model: per-4K arrays, independent of gmem's structures */
static struct { uint8_t mp[NP], pr[NP], sh[NP], fid[NP]; long foff[NP]; uint8_t mem[SZ]; } M;
static long seen[2000], cov_shared, cov_file, cov_exec, cov_partial, cov_wthru, cov_badfd;
static void see(long r) { seen[r < 0 ? (r > -1000 ? -r : 1000 + (-r - 1000)) : 0]++; }

static unsigned m_union(const uint8_t *mp, const uint8_t *pr, unsigned h, int *selfwx)
{
	unsigned u = 0;
	*selfwx = 0;
	for (unsigned k = 0; k < 4; k++) {
		if (!mp[h * 4 + k]) continue;
		u |= pr[h * 4 + k];
		if ((pr[h * 4 + k] & 6) == 6) *selfwx = 1;
	}
	return u;
}

static long m_range(uint64_t a, uint64_t len)
{
	if (!len || ((a | len) & 4095)) return GMEM_EINVAL;
	if (a + len < a) return GMEM_EOVERFLOW;
	if (a < BASE || a + len > BASE + SZ) return GMEM_ERANGE;
	return 0;
}

static void m_fill(unsigned i, int anon, long off, unsigned n, int fid)
{
	for (unsigned k = 0; k < n; k++) {
		long o = off + (long)k * 4096;
		for (unsigned b = 0; b < 4096; b++)
			M.mem[(i + k) * 4096 + b] = (anon || (uint64_t)o + b >= FILESZ) ? 0 : (fid ? rwbuf : filebuf)[o + b];
	}
}

static long m_map(uint64_t a, uint64_t len, unsigned prot, unsigned flags, long off, int fid, int badfd)
{
	unsigned vis = flags & 3;
	int anon = !!(flags & GMEM_MAP_ANON);
	if ((prot & ~7u) || (flags & ~0x1003u) || (vis != 1 && vis != 2) || (anon && vis == 1)) return GMEM_EINVAL;
	if (!anon && (off < 0 || (off & 4095))) return GMEM_EINVAL;
	if (vis == 1 && ((a | len | (uint64_t)off) & 16383)) return GMEM_EINVAL;
	long e = m_range(a, len);
	if (e) return e;
	unsigned i0 = (a - BASE) / 4096, n = len / 4096;
	for (unsigned i = i0; i < i0 + n; i++) if (M.mp[i]) return GMEM_EEXIST;
	uint8_t cm[NP], cp[NP];
	memcpy(cm, M.mp, NP); memcpy(cp, M.pr, NP);
	for (unsigned i = i0; i < i0 + n; i++) { cm[i] = 1; cp[i] = prot; }
	for (unsigned h = i0 / 4; h <= (i0 + n - 1) / 4; h++) {
		int sw;
		unsigned u = m_union(cm, cp, h, &sw);
		if ((u & 6) == 6 && !sw) return GMEM_EWXUNION;
	}
	if (!anon && badfd) return -9;
	if (vis == 1 && (uint64_t)off + len - 16384 >= FILESZ) return GMEM_EINVAL; /* last host page must start in the file */
	if (vis == 1 && (prot & 2) && !fid) return -13; /* read-only fd */
	if ((prot & 6) == 6) return -13;
	for (unsigned i = i0; i < i0 + n; i++) {
		M.mp[i] = 1; M.pr[i] = prot; M.sh[i] = vis == 1; M.fid[i] = fid; M.foff[i] = off + (long)(i - i0) * 4096;
	}
	m_fill(i0, anon, off, n, fid);
	return (long)a;
}

static long m_unmap(uint64_t a, uint64_t len)
{
	long e = m_range(a, len);
	if (e) return e;
	unsigned i0 = (a - BASE) / 4096, n = len / 4096;
	for (unsigned h = i0 / 4; h <= (i0 + n - 1) / 4; h++) {
		int any = 0, all = 1;
		for (unsigned k = 0; k < 4; k++) {
			unsigned i = h * 4 + k;
			any |= M.sh[i];
			all &= i >= i0 && i < i0 + n;
		}
		if (any && !all) return GMEM_EINVAL;
	}
	for (unsigned i = i0; i < i0 + n; i++) { M.mp[i] = M.pr[i] = M.sh[i] = 0; }
	m_fill(i0, 1, 0, n, 0);
	return 0;
}

static long m_protect(uint64_t a, uint64_t len, unsigned prot)
{
	if (prot & ~7u) return GMEM_EINVAL;
	long e = m_range(a, len);
	if (e) return e;
	unsigned i0 = (a - BASE) / 4096, n = len / 4096;
	for (unsigned i = i0; i < i0 + n; i++) if (!M.mp[i]) return GMEM_ENOMEM;
	uint8_t cp[NP];
	memcpy(cp, M.pr, NP);
	for (unsigned i = i0; i < i0 + n; i++) cp[i] = prot;
	for (unsigned h = i0 / 4; h <= (i0 + n - 1) / 4; h++) {
		int sw;
		unsigned u = m_union(M.mp, cp, h, &sw);
		if ((u & 6) == 6 && !sw) return GMEM_EWXUNION;
	}
	for (unsigned h = i0 / 4; h <= (i0 + n - 1) / 4; h++) {
		int sw;
		unsigned u = m_union(M.mp, cp, h, &sw);
		int shro = 0;
		for (unsigned k = 0; k < 4; k++) shro |= M.mp[h * 4 + k] && M.sh[h * 4 + k] && !M.fid[h * 4 + k];
		if (sw || (shro && (u & 2))) return -13;
	}
	memcpy(M.pr, cp, NP);
	return 0;
}

static long m_check(uint64_t a, uint64_t len, unsigned acc)
{
	if (acc & ~7u) return GMEM_EINVAL;
	if (!len) return 0;
	if (a + len < a) return GMEM_EOVERFLOW;
	if (a < BASE || a + len > BASE + SZ) return GMEM_ERANGE;
	for (uint64_t i = (a - BASE) / 4096; i <= (a - BASE + len - 1) / 4096; i++) {
		if (!M.mp[i]) return GMEM_EFAULT;
		if ((M.pr[i] & acc) != acc) return GMEM_EACCES;
	}
	return 0;
}

static char lastop[200];
static void verify(long step)
{
	for (unsigned i = 0; i < NP; i++) {
		long q = gmem_query(pg(i));
		if (q != (M.mp[i] ? (long)M.pr[i] : GMEM_ENOMEM)) { printf("step %ld: query page %u = %ld\n", step, i, q); exit(1); }
	}
	for (unsigned h = 0; h < NP / 4; h++) {
		int sw;
		unsigned u = m_union(M.mp, M.pr, h, &sw);
		int hp = host_prot(BASE + h * 16384ULL);
		if (hp != (int)(u | ((u & 6) ? 1u : 0u))) { /* the host implies R for W or X */ printf("step %ld: host page %u prot %d, union %u\n", step, h, hp, u); exit(1);
		}
		if ((hp & R) && memcmp((void *)(BASE + h * 16384ULL), M.mem + h * 16384, 16384)) {
			for (unsigned k = 0; k < 4; k++)
				if (memcmp((void *)(BASE + h * 16384ULL + k * 4096), M.mem + h * 16384 + k * 4096, 4096))
					printf("step %ld: host page %u sub %u differs (mapped %u shared %u prot %u) after %s\n", step, h, k, M.mp[h * 4 + k], M.sh[h * 4 + k], M.pr[h * 4 + k], lastop);
			exit(1);
		}
	}
}

static void random_run(long ops)
{
	setup();
	memset(&M, 0, sizeof M);
	memcpy(rwbuf, filebuf, FILESZ);
	CHECK(pwrite(fd_rw, filebuf, FILESZ, 0) == FILESZ);
	verify(-1);
	for (long step = 0; step < ops; step++) {
		unsigned kind = rnd() % 100;
		uint64_t ap = rnd() % NP, np = 1 + rnd() % (rnd() % 8 ? 6 : 40);
		if (rnd() % 3 == 0) ap &= ~3ULL;
		uint64_t a = pg(ap), len = np * P;
		unsigned bad = rnd() % 40;
		if (bad == 0) a += 1 + rnd() % 4095;
		else if (bad == 1) len = 0;
		else if (bad == 2) a = pg(NP - rnd() % 3);
		else if (bad == 3) a = 0xFFFFFFFFFFFFF000ULL - (rnd() % 3) * P;
		else if (bad == 4) len += 1 + rnd() % 4095;
		unsigned prots[] = { 0, 1, 1, 3, 3, 3, 5, 5, 2, 4, 3, 1, 6, 7, 1, 3 };
		unsigned prot = prots[rnd() % 16];
		if (rnd() % 40 == 0) prot = 8 + rnd() % 200;
		long r, e;
		if (kind < 32) {
			unsigned fl = PRIV;
			long off = 0, fd = -1;
			int fid = rnd() & 1, badfd = rnd() % 30 == 0;
			unsigned sel = rnd() % 10;
			if (sel < 3) { fl = FILEPRIV; off = (long)(rnd() % 30) * P; }
			else if (sel < 6) {
				fl = GMEM_MAP_SHARED; off = (long)(rnd() % 8) * 16384;
				a = BASE + (rnd() % (NP / 4)) * 16384ULL; len = (1 + rnd() % 2) * 16384ULL;
				if (prot & 2 && !fid && rnd() % 4) prot &= ~2u;
			}
			if (sel < 6) fd = badfd ? 999 : (fid ? fd_rw : fd_ro);
			if (rnd() % 50 == 0) fl = rnd() & 0x1fff;
			e = m_map(a, len, prot, fl, off, fid, badfd);
			cov_badfd += e == -9;
			if (e > 0) { cov_shared += fl == GMEM_MAP_SHARED; cov_file += fl == FILEPRIV; cov_exec += !!(prot & 4); }
			r = gmem_map(a, len, prot, fl, fd, off);
		} else if (kind < 52) {
			if (rnd() % 8 == 0) { a = pg(ap & ~3ULL); len = (1 + rnd() % 8) * 16384ULL; }
			e = m_unmap(a, len);
			cov_partial += e == 0 && (len & 16383);
			r = gmem_unmap(a, len);
		} else if (kind < 76) {
			e = m_protect(a, len, prot);
			r = gmem_protect(a, len, prot);
		} else if (kind < 88) {
			for (int t = 0; t < 8; t++) {
				unsigned i = rnd() % NP;
				unsigned o = rnd() % 4000, n = 1 + rnd() % 90;
				if (!M.mp[i] || !(M.pr[i] & 2) || (M.sh[i] && (!M.fid[i] || M.foff[i] + o + n > FILESZ))) continue;
				for (unsigned b = 0; b < n; b++) {
					uint8_t v = (uint8_t)rnd();
					((uint8_t *)pg(i))[o + b] = v;
					if (!M.sh[i]) { M.mem[i * 4096 + o + b] = v; continue; }
					rwbuf[M.foff[i] + o + b] = v; /* write-through: every mapping of that file page changes */
					for (unsigned j = 0; j < NP; j++) if (M.mp[j] && M.sh[j] && M.fid[j] && M.foff[j] == M.foff[i]) M.mem[j * 4096 + o + b] = v;
				}
				cov_wthru += M.sh[i];
				break;
			}
			e = r = 0;
		} else {
			uint64_t ca = a + (rnd() % 3 ? 0 : rnd() % 4096), cl = (rnd() % 5) ? np * P : rnd() % 20000;
			unsigned acc = rnd() % 9;
			if (rnd() % 30 == 0) acc = 8 + rnd() % 8;
			e = m_check(ca, cl, acc);
			r = gmem_check(ca, cl, acc);
		}
		see(e);
		snprintf(lastop, sizeof lastop, "kind %u a=%llx len=%llx prot=%u r=%ld", kind, (unsigned long long)a, (unsigned long long)len, prot, r);
		if (r != e) { printf("step %ld kind %u: got %ld want %ld (a=%llx len=%llx prot=%u)\n", step, kind, r, e, (unsigned long long)a, (unsigned long long)len, prot); exit(1); }
		verify(step);
	}
	teardown();
}

static void t_strict(void)
{
	unsigned u = 0, inter = 0;
	EQ(gmem_set_strict(1), GMEM_EINVAL);
	EQ(gmem_host_prot(pg(0), &u, &inter), GMEM_EINVAL);
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	fill(0, 4, 0x5a);
	EQ(gmem_set_strict(1), 0);
	EQ(host_prot(pg(0)), PROT_READ | PROT_WRITE);
	EQ(gmem_protect(pg(1), P, 0), 0);
	EQ(gmem_host_prot(pg(1), &u, &inter), 0);
	EQ(u, R | W); EQ(inter, 0);
	EQ(host_prot(pg(0)), 0);
	EQ(gmem_host_prot(pg(0) - P, &u, &inter), GMEM_ERANGE);
	EQ(gmem_host_sync(pg(0), 8, 1), 0);
	EQ(host_prot(pg(0)), PROT_READ | PROT_WRITE);
	EQ(*(volatile unsigned char *)pg(0), 0x5a);
	EQ(gmem_host_sync(pg(0), 8, 0), 0);
	EQ(host_prot(pg(0)), 0);
	EQ(gmem_protect(pg(1), P, R), 0);
	EQ(gmem_protect(pg(2), P, R), 0);
	EQ(gmem_protect(pg(3), P, R), 0);
	EQ(host_prot(pg(0)), PROT_READ);
	/* unmap page 0 while 1..3 are RO: temp RW must zero page 0 and restore strict 0 */
	EQ(gmem_unmap(pg(0), P), 0);
	EQ(host_prot(pg(1)), 0);
	EQ(gmem_host_sync(pg(0), 2 * P, 1), 0);
	EQ(host_prot(pg(1)), PROT_READ);
	CHECK(is_zero(0));
	EQ(gmem_host_sync(pg(0), 2 * P, 0), 0);
	EQ(host_prot(pg(1)), 0);
	EQ(gmem_host_sync(0xFFFFFFFFFFFFFFF0ULL, 32, 1), GMEM_EOVERFLOW);
	EQ(gmem_host_sync(pg(0) - P, P, 1), GMEM_ERANGE);
	/* strict mode with GMEM_PROT_EXEC on a partial/mixed host page must not SIGBUS in icache_inval */
	EQ(gmem_map(pg(0), P, R | X, FILEPRIV, fd_ro, 0), (long)pg(0));
	EQ(host_prot(pg(0)), PROT_READ);
	EQ(gmem_map(pg(4), P, R | X, FILEPRIV, fd_ro, 0), (long)pg(4));
	EQ(host_prot(pg(4)), 0);
	EQ(gmem_unmap(pg(4), P), 0);
	EQ(gmem_map(pg(4), P, R | W, PRIV, -1, 0), (long)pg(4));
	EQ(gmem_protect(pg(4), P, R | X), 0);
	EQ(host_prot(pg(4)), 0);
	EQ(gmem_set_strict(0), 0);
	EQ(host_prot(pg(1)), PROT_READ | PROT_EXEC);
	teardown();
}

/* ---- counted raises, pins and unmap under a pin ---- */

static void child_fault(int sig) { (void)sig; _exit(99); }

/* does a host write to a fault? Tried in a forked child, so neither the test nor the file view here changes */
static int write_faults(uint64_t a)
{
	fflush(stdout);
	pid_t k = fork();
	CHECK(k >= 0);
	if (!k) {
		signal(SIGBUS, child_fault);
		signal(SIGSEGV, child_fault);
		*(volatile uint8_t *)a = 0x42;
		_exit(0);
	}
	int st = 0;
	CHECK(waitpid(k, &st, 0) == k && WIFEXITED(st));
	return WEXITSTATUS(st) == 99;
}

static void t_raise_count(void)
{
	setup();
	EQ(gmem_set_strict(1), 0);
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_map(pg(1), P, 0, PRIV, -1, 0), (long)pg(1));
	CHECK(write_faults(pg(0))); /* mixed: intersection */
	EQ(gmem_host_sync(pg(0), 1, 1), 0);
	EQ(gmem_host_sync(pg(0), 1, 1), 0);
	EQ(gmem_host_sync(pg(0), 1, 0), 0);
	CHECK(!write_faults(pg(0))); /* one raise is still in force */
	EQ(gmem_host_sync(pg(0), 1, 0), 0);
	CHECK(write_faults(pg(0)));
	teardown();
}

/* one 4K page of a pinned host page goes; the neighbours stay */
static void pinned_partial(int strict, int remap_while_pinned)
{
	setup();
	EQ(gmem_set_strict(strict), 0);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	fill(0, 4, 0xaa);
	EQ(gmem_pin(pg(1), P, W), 0);
	EQ(gmem_unmap(pg(1), P), 0);
	EQ(gmem_check(pg(1), 1, R), GMEM_EFAULT);
	EQ(gmem_pin(pg(1), P, R), GMEM_EFAULT);
	CHECK(!write_faults(pg(1)));
	EQ(host_prot(pg(0)), R | W);
	CHECK(((uint8_t *)pg(0))[P - 1] == 0xaa && ((uint8_t *)pg(2))[0] == 0xaa);
	CHECK(is_zero(1));
	fill(1, 1, 0x55); /* the late host write */
	if (!remap_while_pinned) {
		gmem_unpin(pg(1), P);
		EQ(host_prot(pg(0)), strict ? 0 : R | W);
	}
	EQ(gmem_map(pg(1), P, R | W, PRIV, -1, 0), (long)pg(1));
	CHECK(is_zero(1));
	CHECK(((uint8_t *)pg(2))[0] == 0xaa);
	if (remap_while_pinned) gmem_unpin(pg(1), P);
	teardown();
}

/* a whole pinned host page goes: scratch memory until the last lower, then nothing */
static void pinned_whole(int strict, int shared)
{
	setup();
	EQ(gmem_set_strict(strict), 0);
	CHECK(pwrite(fd_rw, filebuf, FILESZ, 0) == FILESZ);
	if (shared) EQ(gmem_map(pg(0), 4 * P, R | W, GMEM_MAP_SHARED, fd_rw, 0), (long)pg(0));
	else EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, W), 0);
	EQ(gmem_pin(pg(1), P, W), 0);
	EQ(gmem_unmap(pg(0), 4 * P), 0);
	EQ(gmem_check(pg(0), 1, R), GMEM_EFAULT);
	CHECK(!write_faults(pg(0)));
	CHECK(is_zero(0));
	fill(0, 1, 0x99);
	uint8_t b = 0;
	CHECK(pread(fd_rw, &b, 1, 0) == 1 && b == filebuf[0]); /* the file is out of reach */
	gmem_unpin(pg(0), P);
	CHECK(!write_faults(pg(0)));
	gmem_unpin(pg(1), P);
	EQ(host_prot(pg(0)), 0);
	CHECK(write_faults(pg(0)));
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	CHECK(is_zero(0));
	teardown();
}

static void t_pinned(void)
{
	for (int strict = 0; strict < 2; strict++) {
		pinned_partial(strict, 0);
		pinned_partial(strict, 1);
		pinned_whole(strict, 0);
		pinned_whole(strict, 1);
	}
}

static void t_pending_fail(void)
{
	int pp[2];
	CHECK(pipe(pp) == 0);
	setup();
	EQ(gmem_set_strict(1), 0);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, W), 0);
	EQ(gmem_unmap(pg(0), 4 * P), 0);
	EQ(gmem_map(pg(0), 4 * P, R | W, FILEPRIV, pp[0], 0), -29); /* pread fails on a pipe */
	EQ(gmem_query(pg(0)), GMEM_ENOMEM);
	CHECK(!write_faults(pg(0)));
	gmem_unpin(pg(0), P);
	CHECK(write_faults(pg(0)));
	teardown();
	close(pp[0]);
	close(pp[1]);
}

/* a shared map over a pinned, unmapped page replaces it and ends the pending state */
static void replace_shared(int strict, int fd)
{
	setup();
	EQ(gmem_set_strict(strict), 0);
	CHECK(pwrite(fd_rw, filebuf, FILESZ, 0) == FILESZ);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, W), 0);
	EQ(gmem_unmap(pg(0), 4 * P), 0);
	/* a shared map that fails after replacing the pages leaves scratch memory, not nothing */
	EQ(gmem_map(pg(0), 4 * P, R | W | X, GMEM_MAP_SHARED, fd_rw, 0), -13);
	CHECK(!write_faults(pg(0)));
	EQ(gmem_map(pg(0), 4 * P, R, GMEM_MAP_SHARED, fd, 0), (long)pg(0));
	EQ(gmem_protect(pg(0), 4 * P, R), 0); /* RW over a read-only file would be refused */
	CHECK(write_faults(pg(0)));           /* and over a writable one would reach the file */
	CHECK(memcmp((void *)pg(0), filebuf, 4 * P) == 0);
	/* unmapped again while still pinned: pending once more */
	EQ(gmem_unmap(pg(0), 4 * P), 0);
	CHECK(!write_faults(pg(0)));
	fill(0, 1, 0x99);
	uint8_t b = 0;
	CHECK(pread(fd_rw, &b, 1, 0) == 1 && b == filebuf[0]);
	gmem_unpin(pg(0), P);
	CHECK(write_faults(pg(0)));
	teardown();
}

static void t_replace(void)
{
	for (int strict = 0; strict < 2; strict++) {
		replace_shared(strict, fd_ro);
		replace_shared(strict, fd_rw);
	}
}

/* several host pages go at once while a later one is pinned: that one alone stays accessible */
static void t_release_pinned(void)
{
	setup();
	EQ(gmem_map(pg(0), 12 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(4), P, W), 0);
	EQ(gmem_unmap(pg(0), 12 * P), 0);
	CHECK(write_faults(pg(0)) && write_faults(pg(8)));
	CHECK(!write_faults(pg(4)));
	gmem_unpin(pg(4), P);
	CHECK(write_faults(pg(4)));
	teardown();
}

/* the neighbours of a pending page ask for X, the pending page must not have it */
static void t_pending_x(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | X, PRIV, -1, 0), (long)pg(0));
	EQ(host_prot(pg(0)), R | X);
	EQ(gmem_pin(pg(1), P, R), 0);
	EQ(gmem_unmap(pg(1), P), 0);
	EQ(host_prot(pg(0)), R | W);
	gmem_unpin(pg(1), P);
	EQ(host_prot(pg(0)), R | X);
	teardown();
}

/* turning strict mode on does not close a page a pin holds open */
static void t_strict_pinned(void)
{
	setup();
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_map(pg(1), P, 0, PRIV, -1, 0), (long)pg(1));
	EQ(gmem_pin(pg(0), P, W), 0);
	EQ(gmem_set_strict(1), 0);
	CHECK(!write_faults(pg(0)));
	gmem_unpin(pg(0), P);
	CHECK(write_faults(pg(0)));
	teardown();
}

/* each change of a host page is recorded for that page and no other */
#define CHANGES(op) do { uint64_t near = gmem_changes(pg(0)), far = gmem_changes(pg(8)); op; \
	CHECK(gmem_changes(pg(0)) != near); EQ(gmem_changes(pg(8)), far); } while (0)
static void t_changes(void)
{
	setup();
	EQ(gmem_changes(BASE - P), 0);
	EQ(gmem_changes(BASE + SZ), 0);
	EQ(gmem_map(pg(8), 4 * P, R | W, PRIV, -1, 0), (long)pg(8)); /* whole: strict mode leaves it alone */
	CHANGES(EQ(gmem_map(pg(0), 2 * P, R | W, PRIV, -1, 0), (long)pg(0)));
	CHANGES(EQ(gmem_protect(pg(1), P, 0), 0));
	CHANGES(EQ(gmem_set_strict(1), 0));
	CHANGES(EQ(gmem_pin(pg(0), P, R), 0));   /* the raise opens the mixed page */
	CHANGES(gmem_unpin(pg(0), P));           /* and the last lower closes it */
	CHANGES(EQ(gmem_unmap(pg(1), P), 0));
	CHANGES(EQ(gmem_set_strict(0), 0); EQ(gmem_pin(pg(0), P, R), 0); EQ(gmem_unmap(pg(0), P), 0));
	CHANGES(gmem_unpin(pg(0), P));           /* finishing a pending page */
	uint64_t a = gmem_changes(pg(0)), b = gmem_changes(pg(4)); /* a range over two host pages records both */
	EQ(gmem_map(pg(2), 4 * P, R | W, PRIV, -1, 0), (long)pg(2));
	CHECK(gmem_changes(pg(0)) != a && gmem_changes(pg(4)) != b);
	teardown();
}

static void t_pin_access(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, R | W), GMEM_EFAULT);
	EQ(gmem_pin(pg(0), P, R), 0);
	gmem_unpin(pg(0), P);
	teardown();
}

/* a partial map under a pin leaves the page pending: a late write into a hole is still cleared at the last lower */
static void t_pend_partial(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, R | W), 0);
	EQ(gmem_unmap(pg(0), 4 * P), 0);
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), (long)pg(0));
	*(volatile uint8_t *)pg(2) = 0x77;
	gmem_unpin(pg(0), P);
	EQ(gmem_map(pg(2), P, R, PRIV, -1, 0), (long)pg(2));
	EQ(*(volatile uint8_t *)pg(2), 0);
	teardown();
}

/* the scratch memory under a pinned page replaces it in one step: a host write in flight never faults */
static _Atomic int writer_stop, writer_on;
static void *pinned_writer(void *arg)
{
	(void)arg;
	while (!writer_stop) {
		*(volatile uint64_t *)pg(0) = 1;
		writer_on = 1;
	}
	return 0;
}

static void t_scratch_atomic(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, R | W), 0);
	writer_stop = writer_on = 0;
	pthread_t t;
	CHECK(pthread_create(&t, 0, pinned_writer, 0) == 0);
	while (!writer_on) {}
	for (unsigned i = 0; i < 3000; i++) {
		EQ(gmem_unmap(pg(0), 4 * P), 0);
		EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	}
	writer_stop = 1;
	CHECK(pthread_join(t, 0) == 0);
	gmem_unpin(pg(0), P);
	teardown();
}

#define RACERS 4
#define RACE_ROUNDS 3000
static _Atomic unsigned race_round, race_done, race_won;

static void *race_map(void *arg)
{
	(void)arg;
	for (unsigned i = 1; i <= RACE_ROUNDS; i++) {
		while (race_round < i) {}
		if (gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0) == (long)pg(0)) race_won++;
		race_done++;
	}
	return 0;
}

/* several threads map the same range at once: exactly one gets it */
static void t_map_race(void)
{
	setup();
	race_round = race_done = race_won = 0;
	pthread_t t[RACERS];
	for (int i = 0; i < RACERS; i++) CHECK(pthread_create(&t[i], 0, race_map, 0) == 0);
	for (unsigned i = 1; i <= RACE_ROUNDS; i++) {
		race_round = i;
		while (race_done < i * RACERS) {}
		if (race_won != i) break;
		EQ(gmem_unmap(pg(0), 4 * P), 0);
	}
	EQ(race_won, RACE_ROUNDS);
	for (int i = 0; i < RACERS; i++) CHECK(pthread_join(t[i], 0) == 0);
	teardown();
}

static void t_pin_undo(void)
{
	setup();
	EQ(gmem_set_strict(1), 0);
	EQ(gmem_map(pg(0), P, 0, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_map(pg(1), 7 * P, R | W, PRIV, -1, 0), (long)pg(1));
	/* fill the second host page's count, so a pin over both raises the first and then fails */
	for (unsigned i = 0; i < 0xffff; i++) EQ(gmem_host_sync(pg(4), 1, 1), 0);
	EQ(gmem_pin(pg(3), 2 * P, R | W), GMEM_EFAULT);
	CHECK(write_faults(pg(3)));
	CHECK(gmem_host_sync(pg(3), 2 * P, 1) != 0);
	CHECK(write_faults(pg(3)));
	for (unsigned i = 0; i < 0xffff; i++) EQ(gmem_host_sync(pg(4), 1, 0), 0);
	EQ(gmem_pin(pg(7), 2 * P, R), GMEM_EFAULT); /* runs into an unmapped page */
	teardown();
}

static void refault(int sig) { (void)sig; (void)gmem_query(pg(0)); }

/* a child that must end with gmem's exit 70 */
static void expect_exit70(void (*body)(void))
{
	fflush(stdout);
	pid_t k = fork();
	CHECK(k >= 0);
	if (!k) {
		alarm(5);
		body();
		_exit(1);
	}
	int st = 0;
	CHECK(waitpid(k, &st, 0) == k);
	CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 70);
}

static void do_underflow(void) { gmem_unpin(pg(0), P); }

static void do_fault_locked(void)
{
	signal(SIGBUS, refault);
	signal(SIGSEGV, refault);
	mprotect((void *)pg(0), GMEM_HOST_PAGE, PROT_NONE); /* behind gmem's back: its zero fill now faults */
	gmem_unmap(pg(1), P);
}

static void t_die(void)
{
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	expect_exit70(do_underflow);
	expect_exit70(do_fault_locked);
	teardown();
}

#define STRESS_THREADS 8
#define STRESS_ROUNDS 100000
static _Atomic int stress_stop, stress_bad;

static void *stress_worker(void *arg)
{
	volatile uint64_t *slot = (volatile uint64_t *)pg(0) + (uintptr_t)arg * 8;
	for (uint64_t i = 1; i <= STRESS_ROUNDS; i++) {
		if ((uintptr_t)arg < 4) { /* half through pin and unpin, so their lock is under load too */
			if (gmem_pin(pg(0), P, R | W)) stress_bad++;
			*slot = i;
			gmem_unpin(pg(0), P);
			continue;
		}
		if (gmem_host_sync(pg(0), P, 1)) stress_bad++;
		*slot = i;
		if (gmem_host_sync(pg(0), P, 0)) stress_bad++;
	}
	return 0;
}

static void *stress_churn(void *arg)
{
	(void)arg;
	for (unsigned i = 0; !stress_stop; i++)
		if (gmem_protect(pg(2), P, i & 1 ? R | W : 0)) stress_bad++;
	return 0;
}

static void t_stress(void)
{
	setup();
	EQ(gmem_set_strict(1), 0);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_protect(pg(1), P, 0), 0); /* stays mixed whatever the neighbour does */
	stress_stop = stress_bad = 0;
	pthread_t t[STRESS_THREADS], churn;
	CHECK(pthread_create(&churn, 0, stress_churn, 0) == 0);
	for (uintptr_t i = 0; i < STRESS_THREADS; i++) CHECK(pthread_create(&t[i], 0, stress_worker, (void *)i) == 0);
	for (int i = 0; i < STRESS_THREADS; i++) CHECK(pthread_join(t[i], 0) == 0);
	stress_stop = 1;
	CHECK(pthread_join(churn, 0) == 0);
	EQ(stress_bad, 0);
	CHECK(write_faults(pg(0))); /* every raise was lowered */
	EQ(gmem_protect(pg(1), 2 * P, R | W), 0);
	for (unsigned i = 0; i < STRESS_THREADS; i++) EQ(((uint64_t *)pg(0))[i * 8], STRESS_ROUNDS);
	teardown();
}

#ifdef GMEM_INJECT
extern unsigned gmem_inject_fail, gmem_inject_calls;
static void inject(unsigned mask) { gmem_inject_calls = 0; gmem_inject_fail = mask; }

/* a host failure after a change is GMEM_EIO, never the host's EINVAL; with the change undone it is the host's code */
static void t_host_errors(void)
{
	/* unmap: any of its host calls fails after pages changed; the table is unmapped all the same */
	for (unsigned k = 0;; k++) {
		setup();
		EQ(gmem_map(pg(0), 12 * P, R, PRIV, -1, 0), (long)pg(0));
		inject(1u << k);
		long r = gmem_unmap(pg(1), 10 * P);
		unsigned calls = gmem_inject_calls;
		inject(0);
		EQ(gmem_query(pg(1)), GMEM_ENOMEM);
		EQ(r, k < calls ? GMEM_EIO : 0);
		teardown();
		if (k >= calls) { CHECK(k >= 3); break; }
	}

	/* protect: the first call fails, then the rollback too */
	setup();
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	inject(1);
	EQ(gmem_protect(pg(0), 4 * P, R), GMEM_EINVAL);
	CHECK(!write_faults(pg(0)));
	inject(3);
	EQ(gmem_protect(pg(0), 4 * P, R), GMEM_EIO);
	inject(0);

	/* a failed raise counts nothing; a failed lower and a failed strict switch are GMEM_EIO */
	EQ(gmem_protect(pg(1), P, 0), 0);
	inject(1);
	EQ(gmem_set_strict(1), GMEM_EIO);
	inject(0);
	EQ(gmem_set_strict(1), 0);
	inject(1);
	EQ(gmem_host_sync(pg(0), P, 1), GMEM_EINVAL);
	inject(0);
	EQ(gmem_host_sync(pg(0), P, 1), 0);
	inject(1);
	EQ(gmem_host_sync(pg(0), P, 0), GMEM_EIO);
	inject(0);
	teardown();

	/* anonymous map: the mprotect fails; then also the rollback's mprotect, or its release */
	static const unsigned masks[] = { 1, 1 | 2, 1 | 4 };
	for (unsigned n = 0; n < 3; n++) {
		setup();
		inject(masks[n]);
		EQ(gmem_map(pg(0), 4 * P, R, PRIV, -1, 0), n ? GMEM_EIO : GMEM_EINVAL);
		inject(0);
		EQ(gmem_query(pg(0)), GMEM_ENOMEM);
		teardown();
	}

	/* memory a failed release or clear left behind is never handed to the next map */
	setup(); /* the release at the last lower of an unmap under a pin fails */
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, R | W), 0);
	EQ(gmem_unmap(pg(0), 4 * P), 0);
	*(volatile uint8_t *)pg(0) = 0x99;
	inject(1);
	EQ(gmem_host_sync(pg(0), P, 0), GMEM_EIO);
	inject(0);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(*(volatile uint8_t *)pg(0), 0);
	teardown();

	setup(); /* the release of a plain unmap fails */
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	*(volatile uint8_t *)pg(1) = 0x55;
	inject(1);
	EQ(gmem_unmap(pg(0), 4 * P), GMEM_EIO);
	inject(0);
	EQ(gmem_map(pg(0), 4 * P, R, PRIV, -1, 0), (long)pg(0));
	EQ(*(volatile uint8_t *)pg(1), 0);
	teardown();

	setup(); /* the scratch mapping over a pinned shared file fails */
	uint8_t was = 0, now = 0;
	CHECK(pread(fd_rw, &was, 1, 0) == 1);
	EQ(gmem_map(pg(0), 4 * P, R | W, GMEM_MAP_SHARED, fd_rw, 0), (long)pg(0));
	EQ(gmem_pin(pg(0), P, R), 0);
	inject(1);
	EQ(gmem_unmap(pg(0), 4 * P), GMEM_EIO);
	inject(0);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	EQ(*(volatile uint8_t *)pg(0), 0);
	*(volatile uint8_t *)pg(0) = (uint8_t)~was;
	CHECK(pread(fd_rw, &now, 1, 0) == 1);
	EQ(now, was);
	gmem_unpin(pg(0), P);
	teardown();

	setup(); /* a partial unmap cannot make the page writable to clear it */
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	*(volatile uint8_t *)pg(1) = 0x55;
	EQ(gmem_protect(pg(0), 4 * P, R), 0);
	inject(1);
	EQ(gmem_unmap(pg(1), P), GMEM_EIO);
	inject(0);
	EQ(gmem_map(pg(1), P, R, PRIV, -1, 0), (long)pg(1));
	EQ(*(volatile uint8_t *)pg(1), 0);
	teardown();

	setup(); /* strict mode: the last mprotect of a partial unmap fails, the page stays writable */
	EQ(gmem_set_strict(1), 0);
	EQ(gmem_map(pg(0), 4 * P, R | W, PRIV, -1, 0), (long)pg(0));
	inject(1);
	EQ(gmem_unmap(pg(1), P), GMEM_EIO);
	inject(0);
	*(volatile uint8_t *)pg(1) = 0x42; /* into the hole */
	EQ(gmem_map(pg(1), P, R, PRIV, -1, 0), (long)pg(1));
	EQ(*(volatile uint8_t *)pg(1), 0);
	EQ(gmem_set_strict(0), 0);
	teardown();

	setup(); /* two stale host pages, and the map that would clean them fails at the second */
	EQ(gmem_map(pg(0), 8 * P, R | W, PRIV, -1, 0), (long)pg(0));
	inject(1);
	EQ(gmem_unmap(pg(0), 8 * P), GMEM_EIO);
	inject(2);
	EQ(gmem_map(pg(0), 8 * P, R | W, PRIV, -1, 0), GMEM_EINVAL);
	inject(0);
	*(volatile uint8_t *)pg(0) = 0x44; /* the first one has its scratch memory, open to the host */
	EQ(gmem_map(pg(0), 8 * P, R, PRIV, -1, 0), (long)pg(0));
	EQ(*(volatile uint8_t *)pg(0), 0);
	teardown();

	setup(); /* a file copy beside a mapped page: the final mprotect fails, then the rollback's too */
	EQ(gmem_map(pg(0), P, R | W, PRIV, -1, 0), (long)pg(0));
	inject(2 | 4);
	EQ(gmem_map(pg(1), P, R, FILEPRIV, fd_ro, 0), GMEM_EIO);
	inject(0);
	EQ(gmem_map(pg(1), P, R, PRIV, -1, 0), (long)pg(1));
	EQ(*(volatile uint8_t *)pg(1), 0);
	teardown();

	/* shared map: the mmap fails, then also the release */
	for (unsigned n = 0; n < 2; n++) {
		setup();
		inject(n ? 3 : 1);
		EQ(gmem_map(pg(0), 4 * P, R, GMEM_MAP_SHARED, fd_rw, 0), n ? GMEM_EIO : GMEM_EINVAL);
		inject(0);
		teardown();
	}
}
#endif

static const struct { const char *name; void (*fn)(void); } thread_tests[] = {
	{ "raise_count", t_raise_count }, { "pinned", t_pinned }, { "pending_fail", t_pending_fail }, { "replace", t_replace },
	{ "release_pinned", t_release_pinned }, { "pending_x", t_pending_x }, { "strict_pinned", t_strict_pinned },
	{ "changes", t_changes }, { "map_race", t_map_race },
	{ "pin_access", t_pin_access }, { "pend_partial", t_pend_partial }, { "scratch_atomic", t_scratch_atomic },
	{ "pin_undo", t_pin_undo }, { "die", t_die }, { "stress", t_stress },
};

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
	snprintf(path, sizeof path, "%s/gmem_rw.bin", argv[1]);
	fd_rw = open(path, O_RDWR | O_CREAT | O_TRUNC, 0600);
	CHECK(fd_rw >= 0 && pwrite(fd_rw, filebuf, FILESZ, 0) == FILESZ);
	alarm(55);
	/* GMEM_TEST names one of the thread tests and runs only it */
	const char *only = getenv("GMEM_TEST");
#ifdef GMEM_INJECT
	if (only && strcmp(only, "host_errors")) return 0;
	t_host_errors();
	printf("gmem_test_inj: PASS (%d checks)\n", checks);
	return 0;
#endif
	for (unsigned k = 0; k < sizeof thread_tests / sizeof *thread_tests; k++)
		if (!only || !strcmp(only, thread_tests[k].name)) thread_tests[k].fn();
	if (only) { printf("gmem_test: PASS %s (%d checks)\n", only, checks); return 0; }
	t_init(); t_negative(); t_bounds(); t_wx(); t_partial_unmap(); t_none_subrange(); t_files(); t_protect_rollback(); t_shared_rw(); t_big(); t_release(); t_errno(); t_icache(); t_check(); t_exec(); t_strict();
	long ops = getenv("GMEM_OPS") ? atol(getenv("GMEM_OPS")) : 20000;
	random_run(ops);
	/* the generator must reach the interesting results, or a green run proves nothing */
	CHECK(seen[0] > ops / 4);
	if (ops >= 5000) CHECK(cov_shared > 20 && cov_file > 200 && cov_exec > 200 && cov_partial > 200 && cov_wthru > 20 && cov_badfd > 10);
	long want[] = { 12, 13, 14, 17, 22, 34, 84, 1000 };
	for (unsigned k = 0; k < sizeof want / sizeof *want; k++) {
		if (ops >= 5000 && !seen[want[k]]) { printf("generator never produced %ld\n", want[k]); return 1; }
	}
	printf("gmem_test: PASS (%d checks, %ld random ops: %ld ok, %ld EEXIST, %ld EWXUNION, %ld EACCES; maps shared %ld file %ld exec %ld, sub-host unmaps %ld)\n",
		checks, ops, seen[0], seen[17], seen[1000], seen[13], cov_shared, cov_file, cov_exec, cov_partial);
	return 0;
}
