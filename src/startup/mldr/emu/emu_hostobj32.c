#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostobj32.h"
#include "emu_guest_alloc32.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define ARENA_ALIGN      16u
#define ARENA_CHUNK_MIN  65536u
#define ARENA_MAX_BLOCK  (1u << 30)

// Block headers live here, not in guest memory, so a guest that overruns or forges one cannot make free accept it.
struct arena_block { uint32_t addr, cap, flags; bool live; };

static pthread_mutex_t g_arena_lock = PTHREAD_MUTEX_INITIALIZER;
static struct arena_block* g_blocks; // sorted by addr
static size_t g_block_count, g_block_cap;
static uint32_t g_bump_cur, g_bump_rem;

static size_t block_lower_bound(uint32_t addr)
{
	size_t lo = 0, hi = g_block_count;
	while (lo < hi) {
		const size_t mid = lo + (hi - lo) / 2u;
		if (g_blocks[mid].addr < addr)
			lo = mid + 1u;
		else
			hi = mid;
	}
	return lo;
}

uint32_t emu_arena32_alloc(size_t size, unsigned flags)
{
	if (size == 0 || flags & ~EMU_ARENA32_SHADOW) {
		errno = EINVAL;
		return 0;
	}
	if (size > ARENA_MAX_BLOCK) {
		errno = ENOMEM;
		return 0;
	}
	const uint32_t cap = ((uint32_t)size + ARENA_ALIGN - 1u) & ~(ARENA_ALIGN - 1u);
	uint32_t addr = 0;

	pthread_mutex_lock(&g_arena_lock);
	for (size_t i = 0; i < g_block_count && !addr; i++) {
		if (!g_blocks[i].live && g_blocks[i].cap == cap) {
			g_blocks[i].live = true;
			g_blocks[i].flags = flags;
			addr = g_blocks[i].addr;
			memset((void*)(uintptr_t)addr, 0, cap);
		}
	}
	if (!addr) {
		if (g_block_count == g_block_cap) {
			const size_t ncap = g_block_cap ? g_block_cap * 2u : 64u;
			struct arena_block* nb = realloc(g_blocks, ncap * sizeof(*nb));
			if (!nb) {
				pthread_mutex_unlock(&g_arena_lock);
				errno = ENOMEM;
				return 0;
			}
			g_blocks = nb;
			g_block_cap = ncap;
		}
		if (g_bump_rem < cap) {
			const size_t page = (size_t)sysconf(_SC_PAGESIZE);
			const size_t want = cap > ARENA_CHUNK_MIN ? cap : ARENA_CHUNK_MIN;
			const size_t map_sz = (want + page - 1u) & ~(page - 1u);
			void* mapped = emu_guest32_host_mmap(NULL, map_sz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
			if (mapped == MAP_FAILED) {
				const int err = errno;
				pthread_mutex_unlock(&g_arena_lock);
				errno = err;
				return 0;
			}
			g_bump_cur = (uint32_t)(uintptr_t)mapped;
			g_bump_rem = (uint32_t)map_sz;
		}
		addr = g_bump_cur;
		g_bump_cur += cap;
		g_bump_rem -= cap;
		const size_t at = block_lower_bound(addr);
		memmove(&g_blocks[at + 1u], &g_blocks[at], (g_block_count - at) * sizeof(*g_blocks));
		g_blocks[at] = (struct arena_block){ .addr = addr, .cap = cap, .flags = flags, .live = true };
		g_block_count++;
	}
	pthread_mutex_unlock(&g_arena_lock);
	return addr;
}

enum emu_arena32_free_result emu_arena32_free(uint32_t addr, bool as_host_owner)
{
	enum emu_arena32_free_result res = EMU_ARENA32_NOT_ARENA;
	pthread_mutex_lock(&g_arena_lock);
	const size_t at = block_lower_bound(addr);
	struct arena_block* b = at < g_block_count && g_blocks[at].addr == addr ? &g_blocks[at] : NULL;
	if (!b) {
		res = EMU_ARENA32_NOT_ARENA;
	} else if (!b->live) {
		res = EMU_ARENA32_DOUBLE_FREE;
	} else if ((b->flags & EMU_ARENA32_SHADOW) && !as_host_owner) {
		res = EMU_ARENA32_SHADOW_REFUSED;
	} else {
		b->live = false;
		res = EMU_ARENA32_FREED;
	}
	pthread_mutex_unlock(&g_arena_lock);
	return res;
}

void emu_hostobj32_fork_lock(void)
{
	pthread_mutex_lock(&g_arena_lock);
}

void emu_hostobj32_fork_reset(void)
{
	g_arena_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
}

void emu_hostobj32_fork_unlock(bool is_child)
{
	if (is_child) {
		emu_hostobj32_fork_reset();
	} else {
		pthread_mutex_unlock(&g_arena_lock);
	}
}
