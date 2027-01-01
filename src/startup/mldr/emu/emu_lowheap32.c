/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The host allocation functions mldr defines (emu_lowheap32.h). dlmalloc is compiled into this file with a "dl"
// prefix; its memory comes from the guest allocator below 4 GiB.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_lowheap32.h"
#include "emu_guest_alloc32.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

static int g_enabled;

// The C library's allocator, looked up with dlsym(RTLD_NEXT) on first use. Its lookup may allocate: what it asks for
// meanwhile comes from a static buffer, which is never given back.
static struct {
	void* (*malloc)(size_t);
	void (*free)(void*);
	void* (*calloc)(size_t, size_t);
	void* (*realloc)(void*, size_t);
	void* (*memalign)(size_t, size_t);
	size_t (*usable_size)(void*);
} g_libc;
static int g_libc_ready;
static __thread int t_resolving;
static _Alignas(16) unsigned char g_boot[64 * 1024];
static size_t g_boot_used;

static void* boot_alloc(size_t n, size_t align)
{
	if (align < 16)
		align = 16;
	size_t at = __atomic_load_n(&g_boot_used, __ATOMIC_RELAXED), start, end;
	do {
		start = (at + align - 1) & ~(align - 1);
		end = start + n;
		if (end > sizeof(g_boot) || end < start) {
			errno = ENOMEM;
			return NULL;
		}
	} while (!__atomic_compare_exchange_n(&g_boot_used, &at, end, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
	return &g_boot[start];
}

static int is_boot(const void* p)
{
	return (const unsigned char*)p >= g_boot && (const unsigned char*)p < g_boot + sizeof(g_boot);
}

static int resolve_libc(void)
{
	if (__atomic_load_n(&g_libc_ready, __ATOMIC_ACQUIRE))
		return 1;
	if (t_resolving)
		return 0;
	t_resolving = 1;
	g_libc.malloc = (void* (*)(size_t))dlsym(RTLD_NEXT, "malloc");
	g_libc.free = (void (*)(void*))dlsym(RTLD_NEXT, "free");
	g_libc.calloc = (void* (*)(size_t, size_t))dlsym(RTLD_NEXT, "calloc");
	g_libc.realloc = (void* (*)(void*, size_t))dlsym(RTLD_NEXT, "realloc");
	g_libc.memalign = (void* (*)(size_t, size_t))dlsym(RTLD_NEXT, "memalign");
	g_libc.usable_size = (size_t (*)(void*))dlsym(RTLD_NEXT, "malloc_usable_size");
	t_resolving = 0;
	if (!g_libc.malloc || !g_libc.free || !g_libc.calloc || !g_libc.realloc || !g_libc.memalign || !g_libc.usable_size)
		abort();
	__atomic_store_n(&g_libc_ready, 1, __ATOMIC_RELEASE);
	return 1;
}

static void* libc_malloc(size_t n) { return resolve_libc() ? g_libc.malloc(n) : boot_alloc(n, 16); }
static void* libc_memalign(size_t a, size_t n) { return resolve_libc() ? g_libc.memalign(a, n) : boot_alloc(n, a); }
static void* libc_calloc(size_t n, size_t size)
{
	if (resolve_libc())
		return g_libc.calloc(n, size);
	size_t total;
	if (__builtin_mul_overflow(n, size, &total)) {
		errno = ENOMEM;
		return NULL;
	}
	return boot_alloc(total, 16); // static memory, zero until used
}

// Set while the low heap maps or unmaps memory: the guest allocator's own allocations (its range table, the maps file
// it reads) then come from the C library, not from the heap that is waiting for them.
static __thread int t_in_low_mmap;

// One bit per 4 KiB page below 4 GiB that the low heap mapped: what free() and realloc() go by.
#define PAGE_SHIFT32 12
static uint64_t g_owned[(1ULL << (32 - PAGE_SHIFT32)) / 64];
static size_t g_footprint;

static void mark_pages(uintptr_t addr, size_t len, int set)
{
	for (uintptr_t page = addr >> PAGE_SHIFT32; page < (addr + len + 4095) >> PAGE_SHIFT32; page++) {
		const uint64_t bit = 1ULL << (page & 63);
		if (set)
			__atomic_fetch_or(&g_owned[page >> 6], bit, __ATOMIC_RELEASE);
		else
			__atomic_fetch_and(&g_owned[page >> 6], ~bit, __ATOMIC_RELEASE);
	}
}

bool emu_lowheap32_owns(const void* p)
{
	const uintptr_t a = (uintptr_t)p;
	if (a == 0 || a >= EMU_GUEST32_TOP)
		return false;
	const uintptr_t page = a >> PAGE_SHIFT32;
	return (__atomic_load_n(&g_owned[page >> 6], __ATOMIC_ACQUIRE) >> (page & 63)) & 1;
}

static void* low_mmap(size_t len)
{
	t_in_low_mmap++;
	void* p = emu_guest32_host_mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE,
		-1, 0);
	t_in_low_mmap--;
	if (p == MAP_FAILED)
		return (void*)~(uintptr_t)0;
	mark_pages((uintptr_t)p, len, 1);
	__atomic_fetch_add(&g_footprint, len, __ATOMIC_RELAXED);
	return p;
}

static int low_munmap(void* p, size_t len)
{
	mark_pages((uintptr_t)p, len, 0);
	t_in_low_mmap++;
	const int rc = emu_guest32_host_munmap(p, len);
	t_in_low_mmap--;
	if (rc == 0)
		__atomic_fetch_sub(&g_footprint, len, __ATOMIC_RELAXED);
	return rc;
}

#define USE_DL_PREFIX 1
#define USE_LOCKS 1
#define LOCK_AT_FORK 1
#define HAVE_MORECORE 0
#define HAVE_MREMAP 0
#define MMAP(s) low_mmap(s)
#define DIRECT_MMAP(s) low_mmap(s)
#define MUNMAP(a, s) low_munmap((a), (s))
#define DEFAULT_GRANULARITY ((size_t)1 << 20)
#define MALLOC_FAILURE_ACTION errno = ENOMEM
#define ABORT_ON_ASSERT_FAILURE 1
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wnull-pointer-arithmetic"
#pragma GCC diagnostic ignored "-Wexpansion-to-defined"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#include "dlmalloc/malloc.c"
#pragma GCC diagnostic pop

static void fork_parent(void) { emu_guest32_fork_unlock(0); }
static void fork_child(void) { emu_guest32_fork_unlock(1); }

void emu_lowheap32_enable(void)
{
	if (__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE))
		return;
	resolve_libc();
	// Before dlmalloc's own fork handlers: prepare handlers run last first, so fork() takes the heap lock before the
	// space lock, the order of a thread whose heap maps memory.
	if (pthread_atfork(emu_guest32_fork_lock, fork_parent, fork_child) != 0)
		abort();
	// dlmalloc's first use registers its fork handlers, which allocates: that has to come from the C library
	dlmallopt(M_GRANULARITY, (int)DEFAULT_GRANULARITY);
	__atomic_store_n(&g_enabled, 1, __ATOMIC_RELEASE);
}

bool emu_lowheap32_enabled(void)
{
	return __atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE) != 0;
}

void emu_lowheap32_fork_lock(void)
{
	if (!emu_lowheap32_enabled())
		emu_guest32_fork_lock();
}

void emu_lowheap32_fork_unlock(bool is_child)
{
	if (!emu_lowheap32_enabled())
		emu_guest32_fork_unlock(is_child);
}

size_t emu_lowheap32_footprint(void)
{
	return __atomic_load_n(&g_footprint, __ATOMIC_RELAXED);
}

void emu_lowheap32_host_alloc_begin(void)
{
	t_in_low_mmap++;
}

void emu_lowheap32_host_alloc_end(void)
{
	t_in_low_mmap--;
}

static inline int use_low(void)
{
	return __atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE) && t_in_low_mmap == 0;
}

#define EXPORT __attribute__((visibility("default")))

EXPORT void* malloc(size_t n)
{
	return use_low() ? dlmalloc(n) : libc_malloc(n);
}

static void (*g_free_hook)(void* p, size_t size);

void emu_lowheap32_set_free_hook(void (*hook)(void* p, size_t size))
{
	__atomic_store_n(&g_free_hook, hook, __ATOMIC_RELEASE);
}

static void block_going(void* p)
{
	void (*hook)(void*, size_t) = __atomic_load_n(&g_free_hook, __ATOMIC_ACQUIRE);
	if (hook != NULL)
		hook(p, dlmalloc_usable_size(p));
}

EXPORT void free(void* p)
{
	if (p == NULL)
		return;
	if (emu_lowheap32_owns(p)) {
		block_going(p);
		dlfree(p);
	}
	else if (!is_boot(p) && resolve_libc())
		g_libc.free(p);
}

EXPORT void* calloc(size_t n, size_t size)
{
	return use_low() ? dlcalloc(n, size) : libc_calloc(n, size);
}

EXPORT void* realloc(void* p, size_t n)
{
	if (p == NULL)
		return malloc(n);
	// a block keeps the allocator it came from: a C library block (one allocated before the low heap was enabled)
	// stays one
	if (emu_lowheap32_owns(p)) {
		// the block may move: what was in it is gone from where it was
		if (n == 0 || dlmalloc_usable_size(p) < n)
			block_going(p);
		return dlrealloc(p, n);
	}
	if (is_boot(p)) { // a bootstrap block: its size is not kept, so copy what fits from the rest of the buffer
		void* q = malloc(n);
		if (q != NULL)
			memcpy(q, p, (size_t)(g_boot + sizeof(g_boot) - (unsigned char*)p) < n ?
				(size_t)(g_boot + sizeof(g_boot) - (unsigned char*)p) : n);
		return q;
	}
	return resolve_libc() ? g_libc.realloc(p, n) : NULL;
}

EXPORT void* reallocarray(void* p, size_t n, size_t size)
{
	size_t total;
	if (__builtin_mul_overflow(n, size, &total)) {
		errno = ENOMEM;
		return NULL;
	}
	return realloc(p, total);
}

EXPORT void* memalign(size_t align, size_t n)
{
	return use_low() ? dlmemalign(align, n) : libc_memalign(align, n);
}

EXPORT void* aligned_alloc(size_t align, size_t n)
{
	return memalign(align, n);
}

EXPORT int posix_memalign(void** out, size_t align, size_t n)
{
	if (use_low())
		return dlposix_memalign(out, align, n);
	if (align < sizeof(void*) || (align & (align - 1)) != 0)
		return EINVAL;
	void* p = libc_memalign(align, n);
	if (p == NULL && n != 0)
		return ENOMEM;
	*out = p;
	return 0;
}

EXPORT void* valloc(size_t n)
{
	return use_low() ? dlvalloc(n) : libc_memalign((size_t)sysconf(_SC_PAGESIZE), n);
}

EXPORT void* pvalloc(size_t n)
{
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	return use_low() ? dlpvalloc(n) : libc_memalign(page, (n + page - 1) & ~(page - 1));
}

EXPORT size_t malloc_usable_size(void* p)
{
	if (p == NULL)
		return 0;
	if (emu_lowheap32_owns(p))
		return dlmalloc_usable_size(p);
	if (is_boot(p) || !resolve_libc())
		return 0;
	return g_libc.usable_size(p);
}
